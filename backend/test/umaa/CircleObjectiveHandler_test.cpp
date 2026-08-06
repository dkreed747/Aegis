#include "aegis/umaa/CircleObjectiveHandler.hpp"

#include <gtest/gtest.h>

#include <array>

#include "aegis/core/Guid.hpp"

using CircleType = UMAA::MM::BaseType::CircleObjectiveType;

static std::string referenceIdText() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0xd8U;
  return aegis::core::Guid(bytes).toString();
}

static CircleType makeCircle(bool withPosition) {
  CircleType circle;
  if (withPosition) {
    ::UMAA::Common::Measurement::GeoPosition2D center;
    center.geodeticLatitude(42.216);
    center.geodeticLongitude(-80.066);
    circle.position(center);
  }
  circle.radius(80.0);
  circle.turnDirection(
      ::UMAA::Common::MaritimeEnumeration::WaterTurnDirectionEnumModule::WaterTurnDirectionEnumType::RIGHT_TURN);
  std::array<uint8_t, 16> referenceId{};
  referenceId[0] = 0xd8U;
  circle.specializationReferenceID(referenceId);
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400000LL);
  circle.specializationReferenceTimestamp(stamp);
  return circle;
}

static aegis::core::SampleMeta validMeta() {
  aegis::core::SampleMeta meta;
  meta.receptionMonotonicNs = 1000U;
  meta.validData = true;
  return meta;
}

TEST(CircleObjectiveHandlerTest, DecodesTheCircleAsAnEqualAxisEllipse) {
  // GIVEN: a positioned 80 m loiter circle
  aegis::umaa::SpecializationIndex index;

  // WHEN: decoded
  aegis::umaa::CircleObjectiveHandler::onSample(makeCircle(true), validMeta(), &index);

  // THEN: one ellipse with equal semi-axes -- the normalized model needs no
  // dedicated circle kind, so the frontend needed zero changes for this
  // specialization
  const aegis::umaa::DecodedSpecialization* decoded = index.find(referenceIdText());
  ASSERT_NE(decoded, nullptr);
  const aegis::state::RenderableFeature& fragment = decoded->fragment;
  EXPECT_TRUE(fragment.decoded);
  EXPECT_EQ(fragment.kindId, "objective");
  ASSERT_EQ(fragment.shapes.size(), 1U);
  EXPECT_EQ(fragment.shapes.front().kind, aegis::state::ShapeKind::ELLIPSE);
  EXPECT_DOUBLE_EQ(fragment.shapes.front().semiMajorM, 80.0);
  EXPECT_DOUBLE_EQ(fragment.shapes.front().semiMinorM, 80.0);
  ASSERT_GE(fragment.details.size(), 2U);
  EXPECT_EQ(fragment.details[1].second, "RIGHT_TURN");
}

TEST(CircleObjectiveHandlerTest, AbsentPositionShipsDetailsWithoutInventedGeometry) {
  // GIVEN: a circle whose optional position is absent
  aegis::umaa::SpecializationIndex index;

  // WHEN: decoded
  aegis::umaa::CircleObjectiveHandler::onSample(makeCircle(false), validMeta(), &index);

  // THEN: the feature reaches the UI with details but NO shapes -- a made-up
  // location would be worse than none
  const aegis::umaa::DecodedSpecialization* decoded = index.find(referenceIdText());
  ASSERT_NE(decoded, nullptr);
  EXPECT_TRUE(decoded->fragment.shapes.empty());
  EXPECT_FALSE(decoded->fragment.details.empty());
}
