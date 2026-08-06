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

static ::UMAA::MM::BaseType::ShapeVariantType makeEllipseShape(aegis::core::flt64_t latDeg,
                                                               aegis::core::flt64_t lonDeg,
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
}

}  // namespace aegis::tools
