#include "aegis/config/ConfigLoader.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <string>

static std::string fullExampleYaml() {
  return R"(aegis:
  domain_id: 7
  api:
    bind: "0.0.0.0"
    port: 9000
    publish_hz: 40
    max_sessions: 8
    heartbeat_ms: 5000
  health:
    default_stale_after_s: 3.0
    default_dead_after_s: 9.0
    discovery:
      enabled: false
      report_unconfigured_topics: false
  channels:
    default_capacity: 1200
    derived_max_skew_ms: 250
  specializations:
    auto_subscribe: false
    stale_after_s: 60.0
  vehicles:
    - guid: "7f3a1c02-9b4e-4d21-a0f5-1122334455aa"
      name: "Ranger"
  topics:
    - id: GlobalPose
      type: "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"
      stale_after_s: 0.5
      dead_after_s: 10.0
    - id: ConditionalReport
      type: "UMAA::MM::ConditionalReport::ConditionalReportType"
      late_join: true
      companions:
        - id: ConditionalReportConditionals
          role: set_element
          type: "UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement"
          late_join: true
)";
}

TEST(ConfigLoaderTest, ParsesEverySectionOfARepresentativeConfig) {
  // GIVEN: a config exercising every section, including a companion reader
  const std::string yaml = fullExampleYaml();

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: every value lands where the daemon will read it, with no errors
  ASSERT_TRUE(result.errors.empty()) << result.errors.front();
  ASSERT_TRUE(result.config.has_value());
  const aegis::config::AegisConfig& config = result.config.value();
  EXPECT_EQ(config.domainId, 7);
  EXPECT_EQ(config.api.bind, "0.0.0.0");
  EXPECT_EQ(config.api.port, 9000);
  EXPECT_EQ(config.api.publishHz, 40);
  EXPECT_EQ(config.api.maxSessions, 8);
  EXPECT_EQ(config.api.heartbeatMs, 5000);
  EXPECT_DOUBLE_EQ(config.health.defaultStaleAfterS, 3.0);
  EXPECT_DOUBLE_EQ(config.health.defaultDeadAfterS, 9.0);
  EXPECT_FALSE(config.health.discovery.enabled);
  EXPECT_FALSE(config.health.discovery.reportUnconfiguredTopics);
  EXPECT_TRUE(config.health.discovery.participants == false);
  EXPECT_EQ(config.channels.defaultCapacity, 1200U);
  EXPECT_EQ(config.channels.derivedMaxSkewMs, 250);
  EXPECT_FALSE(config.specializations.autoSubscribe);
  EXPECT_DOUBLE_EQ(config.specializations.staleAfterS, 60.0);
  ASSERT_EQ(config.vehicles.size(), 1U);
  EXPECT_EQ(config.vehicles.front().name, "Ranger");
  EXPECT_EQ(config.vehicles.front().guid.toString(), "7f3a1c02-9b4e-4d21-a0f5-1122334455aa");
  ASSERT_EQ(config.topics.size(), 2U);
  EXPECT_DOUBLE_EQ(config.topics.front().staleAfterS, 0.5);
  ASSERT_EQ(config.topics.back().companions.size(), 1U);
  EXPECT_EQ(config.topics.back().companions.front().role, "set_element");
  EXPECT_TRUE(config.topics.back().companions.front().lateJoin);
}

TEST(ConfigLoaderTest, AppliesDefaultsWhenSectionsAreAbsent) {
  // GIVEN: the smallest valid config
  const std::string yaml = "aegis:\n  domain_id: 0\n";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: struct defaults hold, and the dispatch tick derives from publish_hz
  ASSERT_TRUE(result.config.has_value());
  const aegis::config::AegisConfig& config = result.config.value();
  EXPECT_EQ(config.api.port, 8420);
  EXPECT_EQ(config.api.publishHz, 20);
  EXPECT_EQ(config.dispatch.tickMs, 50);
  EXPECT_DOUBLE_EQ(config.health.defaultStaleAfterS, 2.0);
  EXPECT_EQ(config.channels.defaultCapacity, 3600U);
  EXPECT_TRUE(config.specializations.autoSubscribe);
}

TEST(ConfigLoaderTest, DerivesDispatchTickFromPublishHzUnlessOverridden) {
  // GIVEN: a 40 Hz publish rate with no dispatch section, and one with an override
  const std::string derived = "aegis:\n  api:\n    publish_hz: 40\n";
  const std::string overridden = "aegis:\n  api:\n    publish_hz: 40\n  dispatch:\n    tick_ms: 100\n";

  // WHEN: both are parsed
  const aegis::config::LoadResult derivedResult = aegis::config::parseConfigText(derived);
  const aegis::config::LoadResult overriddenResult = aegis::config::parseConfigText(overridden);

  // THEN: the tick follows the publish rate unless the file says otherwise
  ASSERT_TRUE(derivedResult.config.has_value());
  EXPECT_EQ(derivedResult.config.value().dispatch.tickMs, 25);
  ASSERT_TRUE(overriddenResult.config.has_value());
  EXPECT_EQ(overriddenResult.config.value().dispatch.tickMs, 100);
}

TEST(ConfigLoaderTest, ReportsAMissingFileAsAnError) {
  // GIVEN: a path that does not exist
  const std::string path = "/nonexistent/aegis.yml";

  // WHEN: it is loaded
  const aegis::config::LoadResult result = aegis::config::loadConfigFile(path);

  // THEN: there is no config and the error names the path
  EXPECT_FALSE(result.config.has_value());
  ASSERT_EQ(result.errors.size(), 1U);
  EXPECT_NE(result.errors.front().find(path), std::string::npos);
}

TEST(ConfigLoaderTest, ReportsMalformedYamlAsAnError) {
  // GIVEN: text that is not YAML
  const std::string yaml = "aegis: [unclosed\n  - ]broken";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the failure is an error, not a crash or a default config
  EXPECT_FALSE(result.config.has_value());
  EXPECT_FALSE(result.errors.empty());
}

TEST(ConfigLoaderTest, CollectsEveryErrorInsteadOfStoppingAtTheFirst) {
  // GIVEN: a config with three independent problems
  const std::string yaml = R"(aegis:
  api:
    port: 99999
  vehicles:
    - guid: "not-a-guid"
      name: "Broken"
  topics:
    - id: A
      type: "T::One"
    - id: A
      type: "T::Two"
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: all three surface in one pass, so the operator fixes the file once
  EXPECT_FALSE(result.config.has_value());
  EXPECT_GE(result.errors.size(), 3U);
}

TEST(ConfigLoaderTest, WarnsOnUnknownKeysButStillParses) {
  // GIVEN: a config carrying a retired section (the old qos block)
  const std::string yaml = R"(aegis:
  qos:
    file: config/AEGIS_QOS_PROFILES.xml
  topics:
    - id: GlobalPose
      type: "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the stale key warns for forward compatibility, without failing the load
  ASSERT_TRUE(result.config.has_value());
  ASSERT_FALSE(result.warnings.empty());
  EXPECT_NE(result.warnings.front().find("qos"), std::string::npos);
}

TEST(ConfigLoaderTest, TopicThresholdsDefaultFromTheHealthSection) {
  // GIVEN: custom health defaults and a topic with no thresholds of its own
  const std::string yaml = R"(aegis:
  health:
    default_stale_after_s: 4.0
    default_dead_after_s: 12.0
  topics:
    - id: GlobalPose
      type: "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the topic inherits the section defaults
  ASSERT_TRUE(result.config.has_value());
  EXPECT_DOUBLE_EQ(result.config.value().topics.front().staleAfterS, 4.0);
  EXPECT_DOUBLE_EQ(result.config.value().topics.front().deadAfterS, 12.0);
}

TEST(ConfigLoaderTest, LiftsTheDefaultDeadThresholdAboveALongStaleOverride) {
  // GIVEN: a slow topic whose stale override exceeds the default dead threshold
  const std::string yaml = R"(aegis:
  topics:
    - id: SASConfig
      type: "UMAA::SEM::SASConfig::SASConfigReportType"
      stale_after_s: 30.0
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: dead is lifted to keep the pair ordered rather than erroring
  ASSERT_TRUE(result.config.has_value());
  EXPECT_DOUBLE_EQ(result.config.value().topics.front().staleAfterS, 30.0);
  EXPECT_DOUBLE_EQ(result.config.value().topics.front().deadAfterS, 60.0);
}

TEST(ConfigLoaderTest, RejectsAnExplicitDeadThresholdBelowStale) {
  // GIVEN: both thresholds explicit and reversed
  const std::string yaml = R"(aegis:
  topics:
    - id: GlobalPose
      type: "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"
      stale_after_s: 5.0
      dead_after_s: 1.0
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the contradiction is an error, not a silent reorder
  EXPECT_FALSE(result.config.has_value());
  EXPECT_FALSE(result.errors.empty());
}

TEST(ConfigLoaderTest, RejectsAnInvalidCompanionRole) {
  // GIVEN: a companion whose role is not a large-collection role
  const std::string yaml = R"(aegis:
  topics:
    - id: ConditionalReport
      type: "UMAA::MM::ConditionalReport::ConditionalReportType"
      companions:
        - id: Elements
          role: sidecar
          type: "T::Elements"
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the bad role is called out by name
  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.errors.empty());
  EXPECT_NE(result.errors.front().find("sidecar"), std::string::npos);
}

TEST(ConfigLoaderTest, RejectsCompanionIdsThatCollideWithTopicIds) {
  // GIVEN: a companion reusing an existing topic id
  const std::string yaml = R"(aegis:
  topics:
    - id: GlobalPose
      type: "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"
    - id: ConditionalReport
      type: "UMAA::MM::ConditionalReport::ConditionalReportType"
      companions:
        - id: GlobalPose
          role: set_element
          type: "T::Elements"
)";

  // WHEN: it is parsed
  const aegis::config::LoadResult result = aegis::config::parseConfigText(yaml);

  // THEN: the collision is an error - health rows key on these ids
  EXPECT_FALSE(result.config.has_value());
  EXPECT_FALSE(result.errors.empty());
}

TEST(ConfigLoaderTest, ResolveConfigPathPrefersFlagThenEnvironment) {
  // GIVEN: both an explicit flag value and an AEGIS_CONFIG environment value
  setenv("AEGIS_CONFIG", "/from/env/aegis.yml", 1);

  // WHEN: resolution runs with and without the flag
  const std::string withFlag = aegis::config::resolveConfigPath("/from/flag/aegis.yml");
  const std::string withoutFlag = aegis::config::resolveConfigPath("");
  unsetenv("AEGIS_CONFIG");

  // THEN: the flag wins outright, and the environment wins over discovery
  EXPECT_EQ(withFlag, "/from/flag/aegis.yml");
  EXPECT_EQ(withoutFlag, "/from/env/aegis.yml");
}
