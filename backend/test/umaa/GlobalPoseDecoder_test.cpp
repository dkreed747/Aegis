#include "aegis/umaa/GlobalPoseDecoder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

#include "aegis/test/MockStateSink.hpp"

using PoseReport = UMAA::SA::GlobalPoseStatus::GlobalPoseReportType;

static const aegis::core::flt64_t kQuarterTurnRadians = 1.5707963267948966;

static PoseReport makeReport() {
  PoseReport report;

  UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(42.218514);
  position.geodeticLongitude(-80.065171);
  report.position(position);

  UMAA::Common::Orientation::Orientation3DNEDType attitude;
  UMAA::Common::Orientation::RollXNEDType roll;
  roll.roll(0.0);
  UMAA::Common::Orientation::PitchYNEDType pitch;
  pitch.pitch(0.0);
  UMAA::Common::Orientation::YawZNEDType yaw;
  yaw.yaw(kQuarterTurnRadians);
  attitude.roll(roll);
  attitude.pitch(pitch);
  attitude.yaw(yaw);
  report.attitude(attitude);

  UMAA::Common::IdentifierType source;
  const std::array<uint8_t, 16> id = {0x7f, 0x3a, 0x1c, 0x02, 0x9b, 0x4e,
                                      0x4d, 0x21, 0xa0, 0xf5, 0x11, 0x22,
                                      0x33, 0x44, 0x55, 0xaa};
  source.id(id);
  report.source(source);

  return report;
}

TEST(GlobalPoseDecoderTest, ConvertsRadiansToDegrees) {
  // GIVEN: a report whose yaw is a quarter turn in radians
  const PoseReport report = makeReport();
  aegis::core::SampleMeta meta;
  meta.validData = true;
  aegis::test::MockStateSink sink;
  aegis::state::PoseSample captured;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<1>(&captured));
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: the console receives degrees. UMAA declares these Radian in
  // Measurements.idl; shipping radians would silently render a 90 degree turn
  // as 1.57.
  EXPECT_NEAR(captured.yawDeg, 90.0, 1e-9);
  EXPECT_NEAR(captured.rollDeg, 0.0, 1e-9);
  EXPECT_NEAR(captured.pitchDeg, 0.0, 1e-9);
}

TEST(GlobalPoseDecoderTest, PartitionsByTheSourceIdentifier) {
  // GIVEN: a report from a known vehicle
  const PoseReport report = makeReport();
  aegis::core::SampleMeta meta;
  aegis::test::MockStateSink sink;
  aegis::state::VehicleId captured;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<0>(&captured));
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: the vehicle key comes from the @key source field, which is what
  // makes per-vehicle partitioning exact rather than heuristic
  EXPECT_EQ(captured.text(), "7f3a1c02-9b4e-4d21-a0f5-1122334455aa");
}

TEST(GlobalPoseDecoderTest, LeavesAbsentOptionalsUnset) {
  // GIVEN: a report that publishes neither depth nor altitude, as the IDL
  // permits -- both are @optional
  const PoseReport report = makeReport();
  aegis::core::SampleMeta meta;
  aegis::test::MockStateSink sink;
  aegis::state::PoseSample captured;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<1>(&captured));
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: they stay absent rather than becoming a plausible zero, so the UI
  // can render an em dash for a field the vehicle does not publish
  EXPECT_FALSE(captured.depthMeters.has_value());
  EXPECT_FALSE(captured.altitudeAboveFloorMeters.has_value());
}

TEST(GlobalPoseDecoderTest, PrefersAltitudeAboveSeaFloorOverAboveGround) {
  // GIVEN: a report carrying both altitudeASF and altitudeAGL with different
  // values
  PoseReport report = makeReport();
  report.altitudeASF(17.31);
  report.altitudeAGL(999.0);
  aegis::core::SampleMeta meta;
  aegis::test::MockStateSink sink;
  aegis::state::PoseSample captured;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<1>(&captured));
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: "Alt above floor" uses above-sea-FLOOR. altitudeAGL is a different
  // quantity and is the easy wrong field to reach for on a UUV.
  ASSERT_TRUE(captured.altitudeAboveFloorMeters.has_value());
  EXPECT_DOUBLE_EQ(captured.altitudeAboveFloorMeters.value(), 17.31);
}

TEST(GlobalPoseDecoderTest, KeepsCourseSeparateFromHeading) {
  // GIVEN: a report where course and attitude yaw disagree, as they do in any
  // crab angle
  PoseReport report = makeReport();
  report.course(0.0);
  aegis::core::SampleMeta meta;
  aegis::test::MockStateSink sink;
  aegis::state::PoseSample captured;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<1>(&captured));
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: both survive. Conflating them would misreport one of the two
  // whenever the vehicle is being set sideways.
  EXPECT_NEAR(captured.yawDeg, 90.0, 1e-9);
  EXPECT_NEAR(captured.courseDeg, 0.0, 1e-9);
}

TEST(GlobalPoseDecoderTest, IgnoresKeyOnlySamples) {
  // GIVEN: a dispose notification, which carries only the key
  const PoseReport report = makeReport();
  aegis::core::SampleMeta meta;
  meta.validData = false;
  meta.disposed = true;
  aegis::test::MockStateSink sink;

  // WHEN: it is decoded
  EXPECT_CALL(sink, applyPose(::testing::_, ::testing::_)).Times(0);
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, &sink);

  // THEN: no pose is applied from a sample whose payload is not present
  SUCCEED();
}

TEST(GlobalPoseDecoderTest, ToleratesNullSink) {
  // GIVEN: a valid report and no sink
  const PoseReport report = makeReport();
  const aegis::core::SampleMeta meta;

  // WHEN: it is decoded into nothing
  const aegis::umaa::GlobalPoseDecoder decoder;
  decoder(report, meta, nullptr);

  // THEN: it returns rather than dereferencing
  SUCCEED();
}

TEST(GlobalPoseDecoderTest, ConvertsUmaaDateTimeToEpochNanoseconds) {
  // GIVEN: a UMAA DateTime of {seconds, nanoseconds}
  UMAA::Common::Measurement::DateTime timestamp;
  timestamp.seconds(1754408541);
  timestamp.nanoseconds(123456789);

  // WHEN: it is converted
  const int64_t epochNanos = aegis::umaa::toEpochNanos(timestamp);

  // THEN: both components survive. umaa-cpp offers chrono -> DateTime but not
  // the reverse, so this direction is Aegis's to own.
  EXPECT_EQ(epochNanos, 1754408541123456789LL);
}
