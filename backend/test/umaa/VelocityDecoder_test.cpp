#include "aegis/umaa/VelocityDecoder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

#include "aegis/test/MockStateSink.hpp"

using VelocityReport = UMAA::SA::VelocityStatus::VelocityReportType;

static const aegis::core::flt64_t kQuarterTurnRadians = 1.5707963267948966;

static VelocityReport makeReport() {
  VelocityReport report;
  ::UMAA::Common::Measurement::Velocity3DPlatformNEDType velocity;
  velocity.northSpeed(1.5);
  velocity.eastSpeed(-0.5);
  velocity.downSpeed(0.25);
  report.velocity(velocity);
  ::UMAA::Common::Measurement::OrientationVel3D rate;
  rate.rollRate(0.0);
  rate.pitchRate(0.0);
  rate.yawRate(kQuarterTurnRadians);
  report.attitudeRate(rate);
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400001LL);
  stamp.nanoseconds(0);
  report.timeStamp(stamp);
  std::array<uint8_t, 16> id{};
  id[0] = 0x7fU;
  ::UMAA::Common::IdentifierType source;
  source.id(id);
  report.source(source);
  return report;
}

static aegis::core::SampleMeta makeMeta() {
  aegis::core::SampleMeta meta;
  meta.receptionMonotonicNs = 99U;
  meta.validData = true;
  return meta;
}

TEST(VelocityDecoderTest, PassesNedSpeedsThroughAndConvertsRatesToDegrees) {
  // GIVEN: a velocity report with NED speeds and a quarter-turn/s yaw rate
  aegis::test::MockStateSink sink;
  aegis::state::VelocitySample captured;
  EXPECT_CALL(sink, applyVelocity(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<1>(&captured));

  // WHEN: it is decoded
  const aegis::umaa::VelocityDecoder decoder;
  decoder(makeReport(), makeMeta(), &sink);

  // THEN: linear speeds are untouched m/s; angular rates become deg/s
  EXPECT_DOUBLE_EQ(captured.northMps, 1.5);
  EXPECT_DOUBLE_EQ(captured.eastMps, -0.5);
  EXPECT_DOUBLE_EQ(captured.downMps, 0.25);
  EXPECT_NEAR(captured.yawRateDps, 90.0, 1e-9);
  EXPECT_DOUBLE_EQ(captured.rollRateDps, 0.0);
}

TEST(VelocityDecoderTest, DropsInvalidSamples) {
  // GIVEN: a key-only sample
  aegis::core::SampleMeta meta = makeMeta();
  meta.validData = false;
  aegis::test::MockStateSink sink;
  EXPECT_CALL(sink, applyVelocity(::testing::_, ::testing::_)).Times(0);

  // WHEN: it is decoded
  const aegis::umaa::VelocityDecoder decoder;
  decoder(makeReport(), meta, &sink);

  // THEN: nothing reaches the sink
}
