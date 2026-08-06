#include "aegis/umaa/SpeedDecoder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

#include "aegis/test/MockStateSink.hpp"

using SpeedReport = UMAA::SA::SpeedStatus::SpeedReportType;

static SpeedReport makeReport() {
  SpeedReport report;
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400000LL);
  stamp.nanoseconds(500000000);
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
  meta.receptionMonotonicNs = 42U;
  meta.validData = true;
  return meta;
}

TEST(SpeedDecoderTest, MapsPresentSpeedsThroughUnchanged) {
  // GIVEN: a report with both speeds present (already m/s on the wire)
  SpeedReport report = makeReport();
  report.speedOverGround(5.83);
  report.speedThroughWater(5.54);
  aegis::test::MockStateSink sink;
  aegis::state::SpeedSample captured;
  EXPECT_CALL(sink, applySpeed(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<1>(&captured));

  // WHEN: it is decoded
  const aegis::umaa::SpeedDecoder decoder;
  decoder(report, makeMeta(), &sink);

  // THEN: no unit conversion happens and the timestamp lands in epoch ns
  ASSERT_TRUE(captured.sogMps.has_value());
  EXPECT_DOUBLE_EQ(captured.sogMps.value(), 5.83);
  ASSERT_TRUE(captured.stwMps.has_value());
  EXPECT_DOUBLE_EQ(captured.stwMps.value(), 5.54);
  EXPECT_EQ(captured.sourceEpochNs, 1754400000500000000LL);
  EXPECT_EQ(captured.receptionMonotonicNs, 42U);
}

TEST(SpeedDecoderTest, AbsentOptionalsStayAbsentNeverZero) {
  // GIVEN: a legal report carrying nothing but timestamp and source
  const SpeedReport report = makeReport();
  aegis::test::MockStateSink sink;
  aegis::state::SpeedSample captured;
  EXPECT_CALL(sink, applySpeed(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<1>(&captured));

  // WHEN: it is decoded
  const aegis::umaa::SpeedDecoder decoder;
  decoder(report, makeMeta(), &sink);

  // THEN: both speeds are absent -- the UI renders an em dash, not 0.00
  EXPECT_FALSE(captured.sogMps.has_value());
  EXPECT_FALSE(captured.stwMps.has_value());
}

TEST(SpeedDecoderTest, KeysTheVehicleOnTheSourceId) {
  // GIVEN: a report from a known source id
  const SpeedReport report = makeReport();
  aegis::test::MockStateSink sink;
  aegis::state::VehicleId vehicle;
  EXPECT_CALL(sink, applySpeed(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<0>(&vehicle));

  // WHEN: it is decoded
  const aegis::umaa::SpeedDecoder decoder;
  decoder(report, makeMeta(), &sink);

  // THEN: SA topics key the vehicle on source.id directly
  EXPECT_EQ(vehicle.text().substr(0, 2), "7f");
}

TEST(SpeedDecoderTest, DropsInvalidSamples) {
  // GIVEN: a key-only (dispose) sample
  aegis::core::SampleMeta meta = makeMeta();
  meta.validData = false;
  aegis::test::MockStateSink sink;
  EXPECT_CALL(sink, applySpeed(::testing::_, ::testing::_)).Times(0);

  // WHEN: it is decoded
  const aegis::umaa::SpeedDecoder decoder;
  decoder(makeReport(), meta, &sink);

  // THEN: nothing reaches the sink
}
