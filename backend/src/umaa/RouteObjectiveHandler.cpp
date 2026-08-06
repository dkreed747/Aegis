#include "aegis/umaa/RouteObjectiveHandler.hpp"

#include <utility>

#include "aegis/dds/QosCatalog.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

const std::string& RouteObjectiveHandler::specializationTopic() const {
  return ::UMAA::MM::BaseType::RouteObjectiveTypeTopic;
}

void RouteObjectiveHandler::createReaders(const SpecializationContext& context) {
  routeHealth_ = std::make_shared<health::TopicHealthRecorder>("RouteObjective", specializationTopic(),
                                                               "RouteObjectiveType", context.staleAfterS,
                                                               context.staleAfterS * 2.0);
  context.healthRegistry->add(routeHealth_);
  elementHealth_ = std::make_shared<health::TopicHealthRecorder>(
      "RouteObjectiveWaypoints", ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElementTopic,
      "RouteObjectiveTypeWaypointsListElement", context.staleAfterS, context.staleAfterS * 2.0);
  context.healthRegistry->add(elementHealth_);

  SpecializationIndex* index = context.index;
  elementReader_ =
      std::make_unique<dds::ListeningReader<::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement>>(
          context.participant->participant(), context.participant->subscriber(),
          ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElementTopic, "RouteObjectiveWaypoints",
          dds::lateJoinReaderQos(), elementHealth_, context.clock, context.dispatcher,
          [this, index](const ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement& element,
                        const core::SampleMeta& meta) { onWaypointElement(element, meta, index); });
  routeReader_ = std::make_unique<dds::ListeningReader<::UMAA::MM::BaseType::RouteObjectiveType>>(
      context.participant->participant(), context.participant->subscriber(), specializationTopic(), "RouteObjective",
      dds::lateJoinReaderQos(), routeHealth_, context.clock, context.dispatcher,
      [this, index](const ::UMAA::MM::BaseType::RouteObjectiveType& sample, const core::SampleMeta& meta) {
        onRoute(sample, meta, index);
      });
  elementReader_->start();
  routeReader_->start();
}

void RouteObjectiveHandler::stop() {
  if (routeReader_ != nullptr) {
    routeReader_->stop();
  }
  if (elementReader_ != nullptr) {
    elementReader_->stop();
  }
}

void RouteObjectiveHandler::onRoute(const ::UMAA::MM::BaseType::RouteObjectiveType& sample,
                                    const core::SampleMeta& meta, SpecializationIndex* index) {
  if (index == nullptr) {
    return;
  }
  const std::string referenceId = toGuid(sample.specializationReferenceID()).toString();
  if (!meta.validData) {
    index->remove(referenceId);
    return;
  }
  const std::string listId = toGuid(sample.waypointsListMetadata().listID()).toString();
  PendingRoute route;
  route.referenceId = referenceId;
  route.routeDescription = sample.routeDescription();
  route.metadata = sample.waypointsListMetadata();
  route.referenceEpochNs = toEpochNanos(sample.specializationReferenceTimestamp());
  route.receptionMonotonicNs = meta.receptionMonotonicNs;
  routesByListId_[listId] = std::move(route);
  tryComplete(listId, index);
}

void RouteObjectiveHandler::onWaypointElement(
    const ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement& element, const core::SampleMeta& meta,
    SpecializationIndex* index) {
  if (meta.validData) {
    assembler_.receiveElement(element);
  } else {
    assembler_.disposeElement(element);
  }
  tryComplete(toGuid(element.listID()).toString(), index);
}

void RouteObjectiveHandler::tryComplete(const std::string& listId, SpecializationIndex* index) {
  if (index == nullptr) {
    return;
  }
  const auto pending = routesByListId_.find(listId);
  if (pending == routesByListId_.end()) {
    return;
  }
  std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> waypoints =
      assembler_.applyMetadata(pending->second.metadata);
  if (!waypoints.has_value()) {
    // Broken chain, cycle, or elements still in flight: keep last-good.
    return;
  }

  DecodedSpecialization spec;
  spec.referenceEpochNs = pending->second.referenceEpochNs;
  spec.receptionMonotonicNs = pending->second.receptionMonotonicNs;
  state::RenderableFeature& fragment = spec.fragment;
  fragment.id = pending->second.referenceId;
  fragment.kindId = "objective";
  fragment.specializationTopic = ::UMAA::MM::BaseType::RouteObjectiveTypeTopic;
  fragment.styleHint = "route";
  fragment.decoded = true;

  state::FeatureShape polyline;
  polyline.kind = state::ShapeKind::POLYLINE;
  int32_t number = 0;
  for (const ::UMAA::MM::BaseType::WaypointType& waypoint : waypoints.value()) {
    ++number;
    const state::GeoPoint position{waypoint.position().geodeticLatitude(), waypoint.position().geodeticLongitude()};
    polyline.points.push_back(position);

    state::FeatureShape point;
    point.kind = state::ShapeKind::POINT;
    point.center = position;
    point.label = waypoint.name().has_value() ? waypoint.name().value() : ("WP" + std::to_string(number));
    point.radiusM = waypoint.captureRadius().distance();
    fragment.shapes.push_back(std::move(point));
  }
  // The polyline leads so the default renderer draws the track under the
  // waypoint markers.
  fragment.shapes.insert(fragment.shapes.begin(), std::move(polyline));

  if (!pending->second.routeDescription.empty()) {
    fragment.details.push_back({"route", pending->second.routeDescription});
  }
  fragment.details.push_back({"waypoints", std::to_string(number)});

  index->upsert(pending->second.referenceId, std::move(spec));
}

}  // namespace aegis::umaa
