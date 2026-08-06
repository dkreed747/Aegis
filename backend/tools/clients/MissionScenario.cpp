#include "clients/MissionScenario.hpp"

#include <chrono>

#include "aegis/dds/QosCatalog.hpp"

static const aegis::core::flt64_t kDegreesToRadians = 0.017453292519943295;

static ::UMAA::Common::Measurement::DateTime scenarioTimestamp() {
  const std::chrono::system_clock::duration now = std::chrono::system_clock::now().time_since_epoch();
  const int64_t totalNanos = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(totalNanos / 1000000000LL);
  stamp.nanoseconds(static_cast<int32_t>(totalNanos % 1000000000LL));
  return stamp;
}

static ::UMAA::MM::BaseType::ShapeVariantType makePolygonShape(
    const std::vector<std::pair<aegis::core::flt64_t, aegis::core::flt64_t>>& points) {
  ::UMAA::MM::BaseType::PolygonVariantType polygon;
  std::vector<::UMAA::Common::Measurement::GeoPosition2D> reference;
  for (const std::pair<aegis::core::flt64_t, aegis::core::flt64_t>& point : points) {
    ::UMAA::Common::Measurement::GeoPosition2D position;
    position.geodeticLatitude(point.first);
    position.geodeticLongitude(point.second);
    reference.push_back(position);
  }
  polygon.referencePoints(reference);
  ::UMAA::MM::BaseType::ShapeVariantType shape;
  shape.ShapeVariantTypeSubtypes().PolygonVariantVariant(polygon);
  return shape;
}

static ::UMAA::MM::BaseType::ShapeVariantType makeEllipseShape(aegis::core::flt64_t latDeg, aegis::core::flt64_t lonDeg,
                                                               aegis::core::flt64_t directionDeg,
                                                               aegis::core::flt64_t semiMajorM,
                                                               aegis::core::flt64_t semiMinorM) {
  ::UMAA::MM::BaseType::EllipseVariantType ellipse;
  ::UMAA::Common::Measurement::GeoPosition2D center;
  center.geodeticLatitude(latDeg);
  center.geodeticLongitude(lonDeg);
  ellipse.centerPosition(center);
  ellipse.direction(directionDeg * kDegreesToRadians);
  ellipse.semiMajorRadius(semiMajorM);
  ellipse.semiMinorRadius(semiMinorM);
  ::UMAA::MM::BaseType::ShapeVariantType shape;
  shape.ShapeVariantTypeSubtypes().EllipseVariantVariant(ellipse);
  return shape;
}

static ::UMAA::Common::Measurement::ElevationVariantType makeDepthElevation(aegis::core::flt64_t meters) {
  ::UMAA::Common::Measurement::DepthVariantType depth;
  depth.depth(meters);
  ::UMAA::Common::Measurement::ElevationVariantType elevation;
  elevation.ElevationVariantTypeSubtypes().DepthVariantVariant(depth);
  return elevation;
}

static ::UMAA::Common::Measurement::ElevationVariantType makeAboveFloorElevation(aegis::core::flt64_t meters) {
  ::UMAA::Common::Measurement::AltitudeASFVariantType altitude;
  altitude.altitude(meters);
  ::UMAA::Common::Measurement::ElevationVariantType elevation;
  elevation.ElevationVariantTypeSubtypes().AltitudeASFVariantVariant(altitude);
  return elevation;
}

namespace aegis::tools {

MissionScenario::MissionScenario(const ::dds::domain::DomainParticipant& participant,
                                 const ::dds::pub::Publisher& publisher, const std::array<uint8_t, 16>& vehicleId,
                                 core::flt64_t originLatitudeDeg, core::flt64_t originLongitudeDeg)
    : vehicleId_(vehicleId),
      originLatitudeDeg_(originLatitudeDeg),
      originLongitudeDeg_(originLongitudeDeg),
      reportWriter_(publisher,
                    ::dds::topic::Topic<::UMAA::MM::ConditionalReport::ConditionalReportType>(
                        participant, ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic),
                    dds::compatibleWriterQos()),
      elementWriter_(publisher,
                     ::dds::topic::Topic<::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement>(
                         participant, ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic),
                     dds::compatibleWriterQos()),
      zoneWriter_(publisher,
                  ::dds::topic::Topic<::UMAA::MM::Conditional::WaterZoneConditionalType>(
                      participant, ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic),
                  dds::compatibleWriterQos()),
      objectiveElementWriter_(publisher,
                              ::dds::topic::Topic<::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement>(
                                  participant, ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElementTopic),
                              dds::compatibleWriterQos()),
      routeWriter_(publisher,
                   ::dds::topic::Topic<::UMAA::MM::BaseType::RouteObjectiveType>(
                       participant, ::UMAA::MM::BaseType::RouteObjectiveTypeTopic),
                   dds::compatibleWriterQos()),
      circleWriter_(publisher,
                    ::dds::topic::Topic<::UMAA::MM::BaseType::CircleObjectiveType>(
                        participant, ::UMAA::MM::BaseType::CircleObjectiveTypeTopic),
                    dds::compatibleWriterQos()),
      waypointWriter_(publisher,
                      ::dds::topic::Topic<::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement>(
                          participant, ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElementTopic),
                      dds::compatibleWriterQos()),
      executionWriter_(publisher,
                       ::dds::topic::Topic<::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType>(
                           participant, ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportTypeTopic),
                       dds::compatibleWriterQos()) {}

std::array<uint8_t, 16> MissionScenario::deriveGuid(uint8_t salt) const {
  std::array<uint8_t, 16> guid = vehicleId_;
  guid[14] = static_cast<uint8_t>(guid[14] ^ salt);
  return guid;
}

void MissionScenario::publishScenario() {
  const ::UMAA::Common::Measurement::DateTime stamp = scenarioTimestamp();
  const std::array<uint8_t, 16> missionServiceId = deriveGuid(0xA1U);
  const std::array<uint8_t, 16> setId = deriveGuid(0xB2U);
  const std::array<uint8_t, 16> alphaElementId = deriveGuid(0xC3U);
  const std::array<uint8_t, 16> bravoElementId = deriveGuid(0xC4U);
  const std::array<uint8_t, 16> alphaSpecId = deriveGuid(0xD5U);
  const std::array<uint8_t, 16> bravoSpecId = deriveGuid(0xD6U);
  const std::array<uint8_t, 16> alphaConditionalId = deriveGuid(0xE7U);
  const std::array<uint8_t, 16> bravoConditionalId = deriveGuid(0xE8U);

  const core::flt64_t lat = originLatitudeDeg_;
  const core::flt64_t lon = originLongitudeDeg_;

  // ALPHA: keep-in polygon around the sim's circle. Ceiling "0 m depth",
  // floor "2 m above floor" -- deliberately one DEPTH arm and one ASF arm so
  // both design strings render.
  ::UMAA::MM::Conditional::WaterZoneConditionalType alpha;
  alpha.zoneKind(::UMAA::Common::MaritimeEnumeration::WaterZoneKindEnumModule::WaterZoneKindEnumType::INSIDE);
  alpha.zone({makePolygonShape({{lat + 0.0030, lon - 0.0042},
                                {lat + 0.0034, lon + 0.0038},
                                {lat - 0.0006, lon + 0.0050},
                                {lat - 0.0036, lon + 0.0006},
                                {lat - 0.0020, lon - 0.0044}})});
  alpha.ceiling(makeDepthElevation(0.0));
  alpha.floor(makeAboveFloorElevation(2.0));
  alpha.specializationReferenceID(alphaSpecId);
  alpha.specializationReferenceTimestamp(stamp);
  zoneWriter_.write(alpha);

  // BRAVO: keep-out ellipse inside the area. Ceiling 3 m depth, floor 15 m
  // depth, matching the design's WATER ZONES card.
  ::UMAA::MM::Conditional::WaterZoneConditionalType bravo;
  bravo.zoneKind(::UMAA::Common::MaritimeEnumeration::WaterZoneKindEnumModule::WaterZoneKindEnumType::OUTSIDE);
  bravo.zone({makeEllipseShape(lat + 0.0016, lon + 0.0021, 45.0, 130.0, 60.0)});
  bravo.ceiling(makeDepthElevation(3.0));
  bravo.floor(makeDepthElevation(15.0));
  bravo.specializationReferenceID(bravoSpecId);
  bravo.specializationReferenceTimestamp(stamp);
  zoneWriter_.write(bravo);

  ::UMAA::MM::Conditional::ConditionalType alphaConditional;
  alphaConditional.conditionalID(alphaConditionalId);
  alphaConditional.name("OpArea Alpha");
  alphaConditional.specializationID(alphaSpecId);
  alphaConditional.specializationTimestamp(stamp);
  alphaConditional.specializationTopic(::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);

  ::UMAA::MM::Conditional::ConditionalType bravoConditional;
  bravoConditional.conditionalID(bravoConditionalId);
  bravoConditional.name("No-Go Bravo");
  bravoConditional.specializationID(bravoSpecId);
  bravoConditional.specializationTimestamp(stamp);
  bravoConditional.specializationTopic(::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);

  ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement alphaElement;
  alphaElement.element(alphaConditional);
  alphaElement.setID(setId);
  alphaElement.elementID(alphaElementId);
  alphaElement.elementTimestamp(stamp);
  elementWriter_.write(alphaElement);

  ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement bravoElement;
  bravoElement.element(bravoConditional);
  bravoElement.setID(setId);
  bravoElement.elementID(bravoElementId);
  bravoElement.elementTimestamp(stamp);
  elementWriter_.write(bravoElement);

  ::UMAA::Common::LargeSetMetadata metadata;
  metadata.setID(setId);
  metadata.updateElementID(bravoElementId);
  metadata.updateElementTimestamp(stamp);
  metadata.size(2);

  ::UMAA::MM::ConditionalReport::ConditionalReportType report;
  report.conditionalsSetMetadata(metadata);
  report.timeStamp(stamp);
  ::UMAA::Common::IdentifierType source;
  source.id(missionServiceId);
  source.parentID(vehicleId_);
  report.source(source);
  reportWriter_.write(report);

  startEpochNs_ = (static_cast<int64_t>(stamp.seconds()) * 1000000000LL) + stamp.nanoseconds();
  publishRoute(stamp);
}

void MissionScenario::publishRoute(const ::UMAA::Common::Measurement::DateTime& stamp) {
  const std::array<uint8_t, 16> routeSpecId = deriveGuid(0xD7U);
  const std::array<uint8_t, 16> objectiveId = deriveGuid(0xE9U);
  const std::array<uint8_t, 16> planSetId = deriveGuid(0xB3U);
  const std::array<uint8_t, 16> planElementId = deriveGuid(0xC5U);
  const std::array<uint8_t, 16> listId = deriveGuid(0xF0U);

  // The objective pool element: name + the specializationTopic STRING that
  // makes the console discover the RouteObjective readers at runtime.
  ::UMAA::MM::BaseType::ObjectiveType objective;
  objective.approvalRequired(false);
  objective.name("Survey Route Alpha");
  objective.objectiveDescription("Synthetic survey legs around the op area");
  objective.objectiveID(objectiveId);
  objective.objectivePriority(100);
  objective.specializationID(routeSpecId);
  objective.specializationTimestamp(stamp);
  objective.specializationTopic(::UMAA::MM::BaseType::RouteObjectiveTypeTopic);

  ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement planElement;
  planElement.element(objective);
  planElement.setID(planSetId);
  planElement.elementID(planElementId);
  planElement.elementTimestamp(stamp);
  objectiveElementWriter_.write(planElement);

  // Five waypoints as a linked list: element order on the wire is shuffled
  // on purpose -- order comes from nextElementID, never arrival.
  const core::flt64_t lat = originLatitudeDeg_;
  const core::flt64_t lon = originLongitudeDeg_;
  const std::pair<core::flt64_t, core::flt64_t> positions[5] = {{lat + 0.0004, lon - 0.0028},
                                                                {lat + 0.0016, lon - 0.0012},
                                                                {lat + 0.0022, lon + 0.0010},
                                                                {lat + 0.0014, lon + 0.0030},
                                                                {lat - 0.0004, lon + 0.0040}};
  std::array<std::array<uint8_t, 16>, 5> waypointElementIds;
  for (uint8_t i = 0U; i < 5U; ++i) {
    waypointElementIds[i] = deriveGuid(static_cast<uint8_t>(0x30U + i));
  }
  const int32_t writeOrder[5] = {2, 0, 4, 1, 3};
  for (int32_t index : writeOrder) {
    ::UMAA::MM::BaseType::WaypointType waypoint;
    ::UMAA::Common::Measurement::GeoPosition2D position;
    position.geodeticLatitude(positions[index].first);
    position.geodeticLongitude(positions[index].second);
    waypoint.position(position);
    waypoint.name(std::string("WP") + std::to_string(index + 1));
    waypoint.waypointID(deriveGuid(static_cast<uint8_t>(0x40U + index)));
    ::UMAA::Common::Distance::DistanceRequirementType captureRadius;
    captureRadius.distance(10.0);
    waypoint.captureRadius(captureRadius);

    ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement element;
    element.element(waypoint);
    element.listID(listId);
    element.elementID(waypointElementIds[static_cast<std::size_t>(index)]);
    element.elementTimestamp(stamp);
    if (index < 4) {
      element.nextElementID(waypointElementIds[static_cast<std::size_t>(index) + 1U]);
    }
    waypointWriter_.write(element);
  }

  ::UMAA::Common::LargeListMetadata listMetadata;
  listMetadata.listID(listId);
  listMetadata.startingElementID(waypointElementIds[0]);
  listMetadata.updateElementID(waypointElementIds[4]);
  listMetadata.updateElementTimestamp(stamp);
  listMetadata.size(5);

  ::UMAA::MM::BaseType::RouteObjectiveType route;
  route.routeDescription("Five survey legs, northeast then south");
  route.specializationReferenceID(routeSpecId);
  route.specializationReferenceTimestamp(stamp);
  route.waypointsListMetadata(listMetadata);
  routeWriter_.write(route);

  // A second objective specialization: a QUEUED loiter circle. Exists to keep
  // the extension point honest -- adding it touched this scenario block, one
  // handler pair, one registerHandler line and one CMake line. Nothing else.
  const std::array<uint8_t, 16> circleSpecId = deriveGuid(0xD8U);
  const std::array<uint8_t, 16> circleObjectiveId = deriveGuid(0xEAU);

  ::UMAA::MM::BaseType::ObjectiveType loiter;
  loiter.approvalRequired(false);
  loiter.name("Loiter Charlie");
  loiter.objectiveDescription("Hold pattern south of the op area");
  loiter.objectiveID(circleObjectiveId);
  loiter.objectivePriority(50);
  loiter.specializationID(circleSpecId);
  loiter.specializationTimestamp(stamp);
  loiter.specializationTopic(::UMAA::MM::BaseType::CircleObjectiveTypeTopic);

  ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement loiterElement;
  loiterElement.element(loiter);
  loiterElement.setID(deriveGuid(0xB3U));
  loiterElement.elementID(deriveGuid(0xC6U));
  loiterElement.elementTimestamp(stamp);
  objectiveElementWriter_.write(loiterElement);

  ::UMAA::MM::BaseType::CircleObjectiveType circle;
  ::UMAA::Common::Measurement::GeoPosition2D circleCenter;
  circleCenter.geodeticLatitude(lat - 0.0022);
  circleCenter.geodeticLongitude(lon - 0.0010);
  circle.position(circleCenter);
  circle.radius(80.0);
  circle.turnDirection(
      ::UMAA::Common::MaritimeEnumeration::WaterTurnDirectionEnumModule::WaterTurnDirectionEnumType::RIGHT_TURN);
  circle.specializationReferenceID(circleSpecId);
  circle.specializationReferenceTimestamp(stamp);
  circleWriter_.write(circle);

  ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType queued;
  queued.state(::UMAA::Common::MaritimeEnumeration::TaskStateEnumModule::TaskStateEnumType::QUEUED);
  queued.feedback("Awaiting survey completion");
  queued.timeStamp(stamp);
  queued.missionID(deriveGuid(0xAAU));
  queued.objectiveID(circleObjectiveId);
  queued.taskID(deriveGuid(0xACU));
  ::UMAA::Common::IdentifierType loiterSource;
  loiterSource.id(deriveGuid(0xA1U));
  loiterSource.parentID(vehicleId_);
  queued.source(loiterSource);
  executionWriter_.write(queued);
}

void MissionScenario::publishExecutionTick(core::flt64_t elapsedSeconds) {
  ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType report;
  report.state(::UMAA::Common::MaritimeEnumeration::TaskStateEnumModule::TaskStateEnumType::EXECUTING);
  const int32_t leg = 1 + (static_cast<int32_t>(elapsedSeconds) / 36) % 5;
  report.feedback("Leg " + std::to_string(leg) + " of 5");
  if (startEpochNs_ > 0) {
    ::UMAA::Common::Measurement::DateTime start;
    start.seconds(startEpochNs_ / 1000000000LL);
    start.nanoseconds(static_cast<int32_t>(startEpochNs_ % 1000000000LL));
    report.startTime(start);
    // The sim's circle repeats every 180 s; call that one "objective pass"
    // so the ETA (and the derived progress bar) stay meaningful.
    ::UMAA::Common::Measurement::DateTime end;
    end.seconds((startEpochNs_ / 1000000000LL) + 180LL);
    end.nanoseconds(0);
    report.endTime(end);
  }
  report.timeStamp(scenarioTimestamp());
  report.missionID(deriveGuid(0xAAU));
  report.objectiveID(deriveGuid(0xE9U));
  report.taskID(deriveGuid(0xABU));
  ::UMAA::Common::IdentifierType source;
  source.id(deriveGuid(0xA1U));
  source.parentID(vehicleId_);
  report.source(source);
  executionWriter_.write(report);
}

}  // namespace aegis::tools
