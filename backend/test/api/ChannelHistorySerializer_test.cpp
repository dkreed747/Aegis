#include "aegis/api/ChannelHistorySerializer.hpp"

#include <gtest/gtest.h>

#include <string>

static aegis::api::ChannelWindow makeWindow() {
  aegis::api::ChannelWindow window;
  window.id = "sog";
  window.sequence = 12U;
  for (int64_t i = 0; i < 100; ++i) {
    // 100 samples over [0, 10000): value ramps 0..99
    window.samples.push_back({i * 100, static_cast<aegis::core::flt32_t>(i)});
  }
  return window;
}

TEST(ChannelHistorySerializerTest, BucketsToMinMaxPairs) {
  // GIVEN: 100 ramped samples bucketed into 10 buckets
  const std::vector<aegis::api::ChannelWindow> windows = {makeWindow()};

  // WHEN: serialized with agg=minmax
  const std::string json = aegis::api::serializeChannelHistory("veh", 0, 10000, 10U, true, windows);

  // THEN: the first bucket spans values 0..9 -- min and max per bucket is the
  // one aggregation that cannot hide a spike
  EXPECT_NE(json.find("\"agg\":\"minmax\""), std::string::npos);
  EXPECT_NE(json.find("\"min\":[0,10,"), std::string::npos);
  EXPECT_NE(json.find("\"max\":[9,19,"), std::string::npos);
  EXPECT_NE(json.find("\"seq\":12"), std::string::npos);
}

TEST(ChannelHistorySerializerTest, RawReturnsEverySample) {
  // GIVEN: a 3-sample window
  aegis::api::ChannelWindow window;
  window.id = "roll";
  window.samples = {{100, 1.5F}, {200, -2.25F}, {300, 0.0F}};

  // WHEN: serialized with agg=raw
  const std::string json = aegis::api::serializeChannelHistory("veh", 0, 1000, 600U, false, {window});

  // THEN: times and values come back untouched, structure-of-arrays
  EXPECT_NE(json.find("\"t\":[100,200,300]"), std::string::npos);
  EXPECT_NE(json.find("\"val\":[1.5,-2.25,0]"), std::string::npos);
}

TEST(ChannelHistorySerializerTest, EmptyWindowsSerializeAsEmptyArrays) {
  // GIVEN: a channel with no samples in range
  aegis::api::ChannelWindow window;
  window.id = "heave";

  // WHEN: serialized
  const std::string json = aegis::api::serializeChannelHistory("veh", 0, 1000, 10U, true, {window});

  // THEN: empty arrays, not missing keys -- the client's SoA parse stays simple
  EXPECT_NE(json.find("\"t\":[]"), std::string::npos);
  EXPECT_NE(json.find("\"min\":[]"), std::string::npos);
}
