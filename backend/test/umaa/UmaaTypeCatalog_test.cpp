#include "aegis/umaa/UmaaTypeCatalog.hpp"

#include <gtest/gtest.h>

TEST(UmaaTypeCatalogTest, KnowsExactlyTheCompiledTypes) {
  // GIVEN: the type names this build compiles readers for
  // WHEN/THEN: each is supported and a not-yet-decoded type is not
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::SA::SpeedStatus::SpeedReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::SA::VelocityStatus::VelocityReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::SEM::SASStatus::SASStatusReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::SEM::SASConfig::SASConfigReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::MM::ConditionalReport::ConditionalReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType"));
  EXPECT_TRUE(aegis::umaa::isSupportedTopicType("UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement"));
  // CTDStatus was explicitly dropped from the 2.0 scope; it stays the
  // unsupported example until someone deliberately adds it.
  EXPECT_FALSE(aegis::umaa::isSupportedTopicType("UMAA::SA::CTDStatus::CTDReportType"));
}

TEST(UmaaTypeCatalogTest, ShortensTypeNamesToTheLastComponent) {
  // GIVEN: a fully qualified UMAA type name
  // WHEN: it is shortened
  // THEN: only the final component remains, and plain names pass through
  EXPECT_EQ(aegis::umaa::shortTypeName("UMAA::SA::SpeedStatus::SpeedReportType"), "SpeedReportType");
  EXPECT_EQ(aegis::umaa::shortTypeName("PlainName"), "PlainName");
}

TEST(UmaaTypeCatalogTest, ReturnsNullForAnUnsupportedTypeBeforeTouchingDds) {
  // GIVEN: a spec whose type is not compiled in, and a context with no
  // participant at all
  aegis::config::TopicSpec spec;
  spec.id = "CTDStatus";
  spec.typeName = "UMAA::SA::CTDStatus::CTDReportType";
  const aegis::umaa::ReaderContext context;

  // WHEN: a runtime is requested
  const std::unique_ptr<aegis::umaa::ITopicRuntime> runtime = aegis::umaa::createTopicRuntime(spec, context);

  // THEN: the answer is null (caller adds the UNSUPPORTED_TYPE health row);
  // the null participant proves the check happens before any DDS work
  EXPECT_EQ(runtime, nullptr);
}
