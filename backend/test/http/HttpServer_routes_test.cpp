#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "aegis/state/ChannelCatalog.hpp"
#include "aegis/state/ChannelStore.hpp"
#include "http/HttpServerFixture.hpp"

static aegis::api::ApiTopicInfo makeTopic(const std::string& id, const std::string& type) {
  aegis::api::ApiTopicInfo topic;
  topic.id = id;
  topic.topic = "UMAA::" + id;
  topic.type = type;
  topic.staleAfterS = 2.0;
  return topic;
}

TEST(HttpServerRoutesTest, ConfigDeclaresTopicsAndRegisteredSpecializations) {
  // GIVEN: a server configured with one topic and one registered specialization
  aegis::http::HttpServerConfig config = testConfig();
  config.topics.push_back(makeTopic("GlobalPose", "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"));
  config.specializationsRegistered.push_back("UMAA::MM::Conditional::WaterZoneConditionalType");
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: the config document is fetched
  const httplib::Result result = harness.client()->Get("/api/v1/config");

  // THEN: both appear, alongside the capability block the client binds to
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("\"GlobalPose\""), std::string::npos);
  EXPECT_NE(result->body.find("WaterZoneConditionalType"), std::string::npos);
  EXPECT_NE(result->body.find("\"tickHz\":20"), std::string::npos);
  EXPECT_NE(result->body.find("\"replay\":false"), std::string::npos);
}

TEST(HttpServerRoutesTest, SeenSpecializationsProviderIsQueriedPerRequest) {
  // GIVEN: a provider whose answer grows between calls
  MockSpecializationsSeen seen;
  EXPECT_CALL(seen, seen())
      .Times(2)
      .WillOnce(::testing::Return(std::vector<std::string>{"First"}))
      .WillOnce(::testing::Return(std::vector<std::string>{"First", "Second"}));

  aegis::http::HttpServerConfig config = testConfig();
  config.seenSpecializationsProvider = [&seen]() { return seen.seen(); };
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: config is fetched twice
  const httplib::Result first = harness.client()->Get("/api/v1/config");
  const httplib::Result second = harness.client()->Get("/api/v1/config");

  // THEN: the second reflects the newer answer, so nothing is cached
  ASSERT_TRUE(first);
  ASSERT_TRUE(second);
  EXPECT_EQ(first->body.find("Second"), std::string::npos);
  EXPECT_NE(second->body.find("Second"), std::string::npos);
}

TEST(HttpServerRoutesTest, VehicleListNamesTheKnownVehicle) {
  // GIVEN: a snapshot carrying one vehicle
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: the vehicle list is fetched
  const httplib::Result result = harness.client()->Get("/api/v1/vehicles");

  // THEN: that vehicle is listed by GUID and display name
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find(aegis::test::testVehicleText()), std::string::npos);
  EXPECT_NE(result->body.find("UUV-01"), std::string::npos);
}

TEST(HttpServerRoutesTest, UnknownVehicleIs404WithErrorEnvelope) {
  // GIVEN: a running server
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: a snapshot is requested for something that is not a GUID
  const httplib::Result result = harness.client()->Get("/api/v1/vehicles/not-a-guid/snapshot");

  // THEN: 404 with the structured error body, not an empty response
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 404);
  EXPECT_NE(result->body.find("vehicle_not_found"), std::string::npos);
}

TEST(HttpServerRoutesTest, HistoryWithoutChannelStoreIs503) {
  // GIVEN: a server constructed with no channel store -- a path aegisd never
  // takes, so nothing else exercises it
  HttpServerHarness harness(testConfig(), sharedSnapshot(), nullptr);

  // WHEN: channel history is requested
  const httplib::Result result =
      harness.client()->Get("/api/v1/vehicles/" + aegis::test::testVehicleText() + "/channels/history");

  // THEN: 503 with the no_channel_store code
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 503);
  EXPECT_NE(result->body.find("no_channel_store"), std::string::npos);
}

TEST(HttpServerRoutesTest, HistoryRejectsUnknownChannelId) {
  // GIVEN: a server with a channel store
  HttpServerHarness harness(testConfig(), sharedSnapshot(), std::make_shared<aegis::state::ChannelStore>(64U));

  // WHEN: history is requested for a channel that does not exist
  const httplib::Result result =
      harness.client()->Get("/api/v1/vehicles/" + aegis::test::testVehicleText() + "/channels/history?ids=nonsense");

  // THEN: 400 naming the offending id
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 400);
  EXPECT_NE(result->body.find("unknown_channel"), std::string::npos);
  EXPECT_NE(result->body.find("nonsense"), std::string::npos);
}

TEST(HttpServerRoutesTest, HistoryRejectsNonIntegerWindow) {
  // GIVEN: a server with a channel store
  HttpServerHarness harness(testConfig(), sharedSnapshot(), std::make_shared<aegis::state::ChannelStore>(64U));

  // WHEN: fromMs is not parseable as an integer
  const httplib::Result result =
      harness.client()->Get("/api/v1/vehicles/" + aegis::test::testVehicleText() + "/channels/history?fromMs=abc");

  // THEN: 400 bad_query rather than an exception escaping the handler
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 400);
  EXPECT_NE(result->body.find("bad_query"), std::string::npos);
}

//! The clamp is not echoed in the document, so assert it where it is
//! observable: an unbounded bucket count would let one request allocate and
//! serialize arbitrarily many entries.
TEST(HttpServerRoutesTest, HistoryClampsPointsToMaximum) {
  // GIVEN: a store holding more samples than the point ceiling
  std::shared_ptr<aegis::state::ChannelStore> store = std::make_shared<aegis::state::ChannelStore>(4000U);
  const int32_t sogIndex = aegis::state::channelIndexOf("sog");
  ASSERT_GE(sogIndex, 0);
  const int64_t nowMs = 1754408541000LL;
  for (int64_t i = 0; i < 3000; ++i) {
    store->append(aegis::test::testVehicle(), static_cast<uint32_t>(sogIndex), nowMs + i, static_cast<float>(i));
  }
  HttpServerHarness harness(testConfig(), sharedSnapshot(), store);

  // WHEN: an absurd point count is requested over the full window
  const httplib::Result result = harness.client()->Get("/api/v1/vehicles/" + aegis::test::testVehicleText() +
                                                       "/channels/history?ids=sog&fromMs=" + std::to_string(nowMs) +
                                                       "&toMs=" + std::to_string(nowMs + 3000) + "&points=999999");

  // THEN: no more buckets come back than the 2000 ceiling allows
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  const std::string::size_type minAt = result->body.find("\"min\":[");
  ASSERT_NE(minAt, std::string::npos);
  const std::string::size_type minEnd = result->body.find(']', minAt);
  ASSERT_NE(minEnd, std::string::npos);
  const std::string minArray = result->body.substr(minAt, minEnd - minAt);
  uint32_t values = minArray.empty() ? 0U : 1U;
  for (const char c : minArray) {
    if (c == ',') {
      ++values;
    }
  }
  EXPECT_GT(values, 1U) << "expected real buckets, got: " << minArray.substr(0, 80);
  EXPECT_LE(values, 2000U) << "points was not clamped to the 2000 ceiling";
}

//! THE frozen-contract guard. The frontend binds to c[13] positionally, so a
//! reorder here silently plots every series against the wrong lane and nothing
//! errors. Nothing else in the tree asserts this order.
TEST(HttpServerRoutesTest, HistoryDefaultsToEveryChannelInWireOrder) {
  // GIVEN: a server with a channel store and no ids filter
  HttpServerHarness harness(testConfig(), sharedSnapshot(), std::make_shared<aegis::state::ChannelStore>(64U));

  // WHEN: history is requested without ids
  const httplib::Result result =
      harness.client()->Get("/api/v1/vehicles/" + aegis::test::testVehicleText() + "/channels/history");

  // THEN: all 13 channels appear, in ChannelCatalog order
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  ASSERT_EQ(aegis::state::channel::kCount, 13U);

  std::string::size_type cursor = 0U;
  for (uint32_t i = 0U; i < aegis::state::channel::kCount; ++i) {
    const std::string needle = "\"id\":\"" + std::string(aegis::state::channelInfo(i).id) + "\"";
    const std::string::size_type at = result->body.find(needle, cursor);
    ASSERT_NE(at, std::string::npos) << "channel " << i << " (" << aegis::state::channelInfo(i).id
                                     << ") missing or out of wire order";
    cursor = at + needle.size();
  }
}

TEST(HttpServerRoutesTest, HealthzAnswersBeforeAnyVehicleExists) {
  // GIVEN: a server whose snapshot has no vehicles at all
  HttpServerHarness harness(testConfig(), std::make_shared<const aegis::state::MonitorSnapshot>());

  // WHEN: the container health probe runs
  const httplib::Result result = harness.client()->Get("/healthz");

  // THEN: it answers ok, because liveness is not readiness
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("\"status\":\"ok\""), std::string::npos);
}

TEST(HttpServerRoutesTest, CorsAbsentByDefault) {
  // GIVEN: a server with no configured CORS origin
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: an API document is fetched
  const httplib::Result result = harness.client()->Get("/api/v1/config");

  // THEN: no ACAO header is sent at all
  ASSERT_TRUE(result);
  EXPECT_FALSE(result->has_header("Access-Control-Allow-Origin"));
}

TEST(HttpServerRoutesTest, CorsPresentOnApiWhenConfigured) {
  // GIVEN: a server with an explicit CORS origin
  aegis::http::HttpServerConfig config = testConfig();
  config.corsOrigin = "http://localhost:5173";
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: an API document is fetched
  const httplib::Result result = harness.client()->Get("/api/v1/config");

  // THEN: the configured origin is echoed
  ASSERT_TRUE(result);
  EXPECT_EQ(result->get_header_value("Access-Control-Allow-Origin"), "http://localhost:5173");
}

TEST(HttpServerRoutesTest, CorsPreflightIs204) {
  // GIVEN: a server with an explicit CORS origin
  aegis::http::HttpServerConfig config = testConfig();
  config.corsOrigin = "http://localhost:5173";
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: a preflight is sent
  const httplib::Result result = harness.client()->Options("/api/v1/config");

  // THEN: 204 with the allowed methods
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 204);
  EXPECT_EQ(result->get_header_value("Access-Control-Allow-Methods"), "GET, OPTIONS");
}

TEST(HttpServerRoutesTest, CorsIsNotAppliedToNonApiPaths) {
  // GIVEN: a server with an explicit CORS origin
  aegis::http::HttpServerConfig config = testConfig();
  config.corsOrigin = "http://localhost:5173";
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: the health probe -- which is not under /api -- is fetched
  const httplib::Result result = harness.client()->Get("/healthz");

  // THEN: it carries no ACAO header
  ASSERT_TRUE(result);
  EXPECT_FALSE(result->has_header("Access-Control-Allow-Origin"));
}
