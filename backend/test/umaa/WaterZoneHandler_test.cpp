#include "aegis/umaa/WaterZoneHandler.hpp"

#include <gtest/gtest.h>

#include <array>

#include "aegis/core/Guid.hpp"

using WaterZone = UMAA::MM::Conditional::WaterZoneConditionalType;
using ZoneKind = UMAA::Common::MaritimeEnumeration::WaterZoneKindEnumModule::WaterZoneKindEnumType;

static std::string referenceIdText() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0xd5U;
  return aegis::core::Guid(bytes).toString();
}

static std::array<uint8_t, 16> referenceGuid() {
  std::array<uint8_t, 16> guid{};
  guid[0] = 0xd5U;
  return guid;
}

static WaterZone makeZone() {
  ::UMAA::MM::BaseType::PolygonVariantType polygon;
  ::UMAA::Common::Measurement::GeoPosition2D a;
  a.geodeticLatitude(42.22);
  a.geodeticLongitude(-80.07);
  ::UMAA::Common::Measurement::GeoPosition2D b;
  b.geodeticLatitude(42.23);
  b.geodeticLongitude(-80.06);
  ::UMAA::Common::Measurement::GeoPosition2D c;
  c.geodeticLatitude(42.21);
  c.geodeticLongitude(-80.05);
  polygon.referencePoints({a, b, c});
  ::UMAA::MM::BaseType::ShapeVariantType polygonShape;
  polygonShape.ShapeVariantTypeSubtypes().PolygonVariantVariant(polygon);

  ::UMAA::MM::BaseType::EllipseVariantType ellipse;
  ::UMAA::Common::Measurement::GeoPosition2D center;
  center.geodeticLatitude(42.225);
  center.geodeticLongitude(-80.055);
  ellipse.centerPosition(center);
  ellipse.direction(0.7853981633974483);
  ellipse.semiMajorRadius(130.0);
  ellipse.semiMinorRadius(60.0);
  ::UMAA::MM::BaseType::ShapeVariantType ellipseShape;
  ellipseShape.ShapeVariantTypeSubtypes().EllipseVariantVariant(ellipse);

  ::UMAA::Common::Measurement::DepthVariantType depth;
  depth.depth(0.0);
  ::UMAA::Common::Measurement::ElevationVariantType ceiling;
  ceiling.ElevationVariantTypeSubtypes().DepthVariantVariant(depth);
  ::UMAA::Common::Measurement::AltitudeASFVariantType altitude;
  altitude.altitude(2.0);
  ::UMAA::Common::Measurement::ElevationVariantType floor;
  floor.ElevationVariantTypeSubtypes().AltitudeASFVariantVariant(altitude);

  WaterZone zone;
  zone.zoneKind(ZoneKind::INSIDE);
  zone.zone({polygonShape, ellipseShape});
  zone.ceiling(ceiling);
  zone.floor(floor);
  zone.specializationReferenceID(referenceGuid());
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400000LL);
  zone.specializationReferenceTimestamp(stamp);
  return zone;
}

static aegis::core::SampleMeta validMeta() {
  aegis::core::SampleMeta meta;
  meta.receptionMonotonicNs = 1000U;
  meta.validData = true;
  return meta;
}

TEST(WaterZoneHandlerTest, DecodesAMultiShapeZoneWithBothElevationArms) {
  // GIVEN: a keep-in zone made of a polygon AND an ellipse -- the zone field
  // is a vector, and a single-shape model would break here
  aegis::umaa::SpecializationIndex index;

  // WHEN: the sample is decoded
  aegis::umaa::WaterZoneHandler::onSample(makeZone(), validMeta(), &index);

  // THEN: one fragment with two shapes, keep-in styling, and the DEPTH
  // ceiling / ASF floor pair the design's "0 m depth"/"2 m above floor" needs
  const aegis::umaa::DecodedSpecialization* decoded = index.find(referenceIdText());
  ASSERT_NE(decoded, nullptr);
  const aegis::state::RenderableFeature& fragment = decoded->fragment;
  EXPECT_TRUE(fragment.decoded);
  EXPECT_EQ(fragment.styleHint, "keepIn");
  EXPECT_EQ(fragment.kindId, "conditional");
  ASSERT_EQ(fragment.shapes.size(), 2U);
  EXPECT_EQ(fragment.shapes[0].kind, aegis::state::ShapeKind::POLYGON);
  EXPECT_EQ(fragment.shapes[0].points.size(), 3U);
  EXPECT_EQ(fragment.shapes[1].kind, aegis::state::ShapeKind::ELLIPSE);
  EXPECT_NEAR(fragment.shapes[1].directionDeg, 45.0, 1e-9);
  ASSERT_TRUE(fragment.ceiling.has_value());
  EXPECT_EQ(fragment.ceiling.value().ref, aegis::state::ElevationRef::DEPTH);
  ASSERT_TRUE(fragment.floor.has_value());
  EXPECT_EQ(fragment.floor.value().ref, aegis::state::ElevationRef::ASF);
  EXPECT_DOUBLE_EQ(fragment.floor.value().meters, 2.0);
}

TEST(WaterZoneHandlerTest, KeepOutZonesGetTheKeepOutStyle) {
  // GIVEN: an OUTSIDE zone
  aegis::umaa::SpecializationIndex index;
  WaterZone zone = makeZone();
  zone.zoneKind(ZoneKind::OUTSIDE);

  // WHEN: decoded
  aegis::umaa::WaterZoneHandler::onSample(zone, validMeta(), &index);

  // THEN: the style hint is keepOut -- red dashed on the map
  ASSERT_EQ(index.size(), 1U);
  const aegis::umaa::DecodedSpecialization* decoded = index.find(referenceIdText());
  ASSERT_NE(decoded, nullptr);
  EXPECT_EQ(decoded->fragment.styleHint, "keepOut");
}

TEST(WaterZoneHandlerTest, DisposeRetiresTheIndexEntry) {
  // GIVEN: a decoded zone in the index
  aegis::umaa::SpecializationIndex index;
  aegis::umaa::WaterZoneHandler::onSample(makeZone(), validMeta(), &index);
  ASSERT_EQ(index.size(), 1U);

  // WHEN: a key-only dispose sample arrives (only the reference id is valid)
  WaterZone keyOnly;
  keyOnly.specializationReferenceID(referenceGuid());
  aegis::core::SampleMeta meta;
  meta.validData = false;
  aegis::umaa::WaterZoneHandler::onSample(keyOnly, meta, &index);

  // THEN: the entry is gone
  EXPECT_EQ(index.size(), 0U);
}
