#include "aegis/umaa/CircleObjectiveHandler.hpp"

#include <utility>

#include "aegis/dds/QosCatalog.hpp"
#include "aegis/umaa/ElevationDecoder.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"

using TurnDirection = UMAA::Common::MaritimeEnumeration::WaterTurnDirectionEnumModule::WaterTurnDirectionEnumType;

namespace aegis::umaa {

const std::string& CircleObjectiveHandler::specializationTopic() const {
  return ::UMAA::MM::BaseType::CircleObjectiveTypeTopic;
}

void CircleObjectiveHandler::createReaders(const SpecializationContext& context) {
  health_ = std::make_shared<health::TopicHealthRecorder>("CircleObjective", specializationTopic(),
                                                          "CircleObjectiveType", context.staleAfterS,
                                                          context.staleAfterS * 2.0);
  context.healthRegistry->add(health_);
  SpecializationIndex* index = context.index;
  reader_ = std::make_unique<dds::ListeningReader<::UMAA::MM::BaseType::CircleObjectiveType>>(
      context.participant->participant(), context.participant->subscriber(), specializationTopic(), "CircleObjective",
      dds::lateJoinReaderQos(), health_, context.clock, context.dispatcher,
      [index](const ::UMAA::MM::BaseType::CircleObjectiveType& sample, const core::SampleMeta& meta) {
        onSample(sample, meta, index);
      });
  reader_->start();
}

void CircleObjectiveHandler::stop() {
  if (reader_ != nullptr) {
    reader_->stop();
  }
}

void CircleObjectiveHandler::onSample(const ::UMAA::MM::BaseType::CircleObjectiveType& sample,
                                      const core::SampleMeta& meta, SpecializationIndex* index) {
  if (index == nullptr) {
    return;
  }
  const std::string referenceId = toGuid(sample.specializationReferenceID()).toString();
  if (!meta.validData) {
    index->remove(referenceId);
    return;
  }

  DecodedSpecialization spec;
  spec.referenceEpochNs = toEpochNanos(sample.specializationReferenceTimestamp());
  spec.receptionMonotonicNs = meta.receptionMonotonicNs;

  state::RenderableFeature& fragment = spec.fragment;
  fragment.id = referenceId;
  fragment.kindId = "objective";
  fragment.specializationTopic = ::UMAA::MM::BaseType::CircleObjectiveTypeTopic;
  fragment.styleHint = "area";
  fragment.decoded = true;

  // Position is @optional: a circle without one still reaches the UI as a
  // detail-rows-only feature rather than an invented location.
  if (sample.position().has_value()) {
    state::FeatureShape circle;
    circle.kind = state::ShapeKind::ELLIPSE;
    circle.center = {sample.position().value().geodeticLatitude(), sample.position().value().geodeticLongitude()};
    circle.semiMajorM = sample.radius();
    circle.semiMinorM = sample.radius();
    fragment.shapes.push_back(std::move(circle));
  }

  fragment.details.push_back({"radius", std::to_string(static_cast<int64_t>(sample.radius())) + " m"});
  fragment.details.push_back(
      {"turn", (sample.turnDirection() == TurnDirection::LEFT_TURN) ? "LEFT_TURN" : "RIGHT_TURN"});
  if (sample.loops().has_value()) {
    fragment.details.push_back({"loops", std::to_string(static_cast<int64_t>(sample.loops().value()))});
  }

  index->upsert(referenceId, std::move(spec));
}

}  // namespace aegis::umaa
