#include "aegis/umaa/SASConfigDecoder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

#include "aegis/test/MockStateSink.hpp"

using SasConfigReport = UMAA::SEM::SASConfig::SASConfigReportType;
using AutoOffMode = UMAA::Common::MaritimeEnumeration::AutoOffModeEnumModule::AutoOffModeEnumType;

static SasConfigReport makeReport() {
  SasConfigReport report;
  report.autoOffMode(AutoOffMode::SHUTDOWN);
  report.name("uri://sas/hf-900khz");
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400003LL);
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

TEST(SASConfigDecoderTest, CarriesTheProfileUriAndAutoOffWord) {
  // GIVEN: a config report naming its profile
  aegis::core::SampleMeta meta;
  meta.validData = true;
  aegis::test::MockStateSink sink;
  aegis::state::SasConfigSample captured;
  EXPECT_CALL(sink, applySasConfig(::testing::_, ::testing::_, ::testing::_))
      .WillOnce(::testing::SaveArg<2>(&captured));

  // WHEN: it is decoded
  const aegis::umaa::SASConfigDecoder decoder;
  decoder(makeReport(), meta, &sink);

  // THEN: the URI string and the auto-off word pass through -- there is no
  // frequency field in the UMAA type to invent one from
  EXPECT_EQ(captured.nameUri, "uri://sas/hf-900khz");
  EXPECT_EQ(captured.autoOffMode, "SHUTDOWN");
}

TEST(SASConfigDecoderTest, DropsInvalidSamples) {
  // GIVEN: a key-only sample
  aegis::core::SampleMeta meta;
  meta.validData = false;
  aegis::test::MockStateSink sink;
  EXPECT_CALL(sink, applySasConfig(::testing::_, ::testing::_, ::testing::_)).Times(0);

  // WHEN: it is decoded
  const aegis::umaa::SASConfigDecoder decoder;
  decoder(makeReport(), meta, &sink);

  // THEN: nothing reaches the sink
}
