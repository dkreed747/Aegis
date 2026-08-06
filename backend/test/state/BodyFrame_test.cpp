#include "aegis/state/BodyFrame.hpp"

#include <gtest/gtest.h>

static const aegis::core::flt64_t kTolerance = 1e-9;

TEST(BodyFrameTest, IdentityAttitudePassesNedThrough) {
  // GIVEN: a level vehicle pointing north
  // WHEN: NED velocity (1, 2, 3) is rotated
  const aegis::state::BodyFrameVelocity body = aegis::state::toBodyFrame(0.0, 0.0, 0.0, 1.0, 2.0, 3.0);

  // THEN: body axes coincide with NED
  EXPECT_NEAR(body.surgeMps, 1.0, kTolerance);
  EXPECT_NEAR(body.swayMps, 2.0, kTolerance);
  EXPECT_NEAR(body.heaveMps, 3.0, kTolerance);
}

TEST(BodyFrameTest, NoseEastMovingNorthIsPureNegativeSway) {
  // GIVEN: a level vehicle with the nose pointing east (yaw 90)
  // WHEN: it is being carried north
  const aegis::state::BodyFrameVelocity body = aegis::state::toBodyFrame(0.0, 0.0, 90.0, 1.0, 0.0, 0.0);

  // THEN: motion is entirely to port -- negative sway, no surge
  EXPECT_NEAR(body.surgeMps, 0.0, kTolerance);
  EXPECT_NEAR(body.swayMps, -1.0, kTolerance);
  EXPECT_NEAR(body.heaveMps, 0.0, kTolerance);
}

TEST(BodyFrameTest, NoseEastMovingEastIsPureSurge) {
  // GIVEN: a level vehicle with the nose pointing east
  // WHEN: it moves east
  const aegis::state::BodyFrameVelocity body = aegis::state::toBodyFrame(0.0, 0.0, 90.0, 0.0, 1.0, 0.0);

  // THEN: motion is straight ahead
  EXPECT_NEAR(body.surgeMps, 1.0, kTolerance);
  EXPECT_NEAR(body.swayMps, 0.0, kTolerance);
  EXPECT_NEAR(body.heaveMps, 0.0, kTolerance);
}

TEST(BodyFrameTest, NoseUpSinkingIsNegativeSurge) {
  // GIVEN: a vehicle pitched straight up (pitch +90)
  // WHEN: it sinks (positive down velocity)
  const aegis::state::BodyFrameVelocity body = aegis::state::toBodyFrame(0.0, 90.0, 0.0, 0.0, 0.0, 1.0);

  // THEN: the water moves past it tail-first -- negative surge
  EXPECT_NEAR(body.surgeMps, -1.0, kTolerance);
  EXPECT_NEAR(body.swayMps, 0.0, kTolerance);
  EXPECT_NEAR(body.heaveMps, 0.0, kTolerance);
}

TEST(BodyFrameTest, RolledAndYawedSinkingLandsOnTheSwayAxis) {
  // GIVEN: nose east and rolled 90 degrees starboard-down
  // WHEN: the vehicle sinks
  const aegis::state::BodyFrameVelocity body = aegis::state::toBodyFrame(90.0, 0.0, 90.0, 0.0, 0.0, 1.0);

  // THEN: down in the world is the starboard body axis
  EXPECT_NEAR(body.surgeMps, 0.0, kTolerance);
  EXPECT_NEAR(body.swayMps, 1.0, kTolerance);
  EXPECT_NEAR(body.heaveMps, 0.0, kTolerance);
}
