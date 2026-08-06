#include "aegis/umaa/SASStatusDecoder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

#include "aegis/test/MockStateSink.hpp"

using SasStatusReport = UMAA::SEM::SASStatus::SASStatusReportType;
using ActivationState = UMAA::Common::MaritimeEnumeration::ActivationStateEnumModule::ActivationStateEnumType;

static SasStatusReport makeReport() {
  SasStatusReport report;
  report.currentState(ActivationState::READY);
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400002LL);
  stamp.nanoseconds(0);
  report.timeStamp(stamp);
  std::array<uint8_t, 16> serviceId{};
  serviceId[0] = 0x11U;
  std::array<uint8_t, 16> vehicleId{};
  vehicleId[0] = 0x7fU;
  ::UMAA::Common::IdentifierType source;
  source.id(serviceId);
  source.parentID(vehicleId);
  report.source(source);
  return report;
}

static aegis::core::SampleMeta makeMeta() {
  aegis::core::SampleMeta meta;
  meta.validData = true;
  return meta;
}

TEST(SASStatusDecoderTest, AssociatesTheVehicleThroughParentIdAndKeysThePayloadOnTheServiceId) {
  // GIVEN: a status whose source.id is the SERVICE and parentID the vehicle
  aegis::test::MockStateSink sink;
  aegis::state::VehicleId vehicle;
  aegis::core::Guid payload;
  EXPECT_CALL(sink, applySasStatus(::testing::_, ::testing::_, ::testing::_))
      .WillOnce(::testing::DoAll(::testing::SaveArg<0>(&vehicle), ::testing::SaveArg<1>(&payload)));

  // WHEN: it is decoded
  const aegis::umaa::SASStatusDecoder decoder;
  decoder(makeReport(), makeMeta(), &sink);

  // THEN: the record lands on the vehicle while the merge key is the service
  EXPECT_EQ(vehicle.text().substr(0, 2), "7f");
  EXPECT_EQ(payload.toString().substr(0, 2), "11");
}

TEST(SASStatusDecoderTest, TranslatesTheActivationStateToItsWord) {
  // GIVEN: a READY status
  aegis::test::MockStateSink sink;
  aegis::state::SasStatusSample captured;
  EXPECT_CALL(sink, applySasStatus(::testing::_, ::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<2>(&captured));

  // WHEN: it is decoded
  const aegis::umaa::SASStatusDecoder decoder;
  decoder(makeReport(), makeMeta(), &sink);

  // THEN: the enum becomes the UI's status word
  EXPECT_EQ(captured.state, "READY");
}

TEST(SASStatusDecoderTest, DropsInvalidSamples) {
  // GIVEN: a key-only sample
  aegis::core::SampleMeta meta;
  meta.validData = false;
  aegis::test::MockStateSink sink;
  EXPECT_CALL(sink, applySasStatus(::testing::_, ::testing::_, ::testing::_)).Times(0);

  // WHEN: it is decoded
  const aegis::umaa::SASStatusDecoder decoder;
  decoder(makeReport(), meta, &sink);

  // THEN: nothing reaches the sink
}
