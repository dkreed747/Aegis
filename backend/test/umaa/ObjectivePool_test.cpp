#include "aegis/umaa/ObjectivePool.hpp"

#include <gtest/gtest.h>

#include <array>

#include "aegis/core/Guid.hpp"
#include "aegis/umaa/SpecializationRegistry.hpp"

static std::array<uint8_t, 16> guidWith(uint8_t last) {
  std::array<uint8_t, 16> guid{};
  guid[15] = last;
  return guid;
}

static std::string guidText(uint8_t last) {
  aegis::core::Guid::Bytes bytes{};
  bytes[15] = last;
  return aegis::core::Guid(bytes).toString();
}

static ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement makeElement(uint8_t objectiveLast, uint8_t specLast) {
  ::UMAA::MM::BaseType::ObjectiveType objective;
  objective.approvalRequired(false);
  objective.name("Survey Route Alpha");
  objective.objectiveDescription("test");
  objective.objectiveID(guidWith(objectiveLast));
  objective.objectivePriority(100);
  objective.specializationID(guidWith(specLast));
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(100);
  objective.specializationTimestamp(stamp);
  objective.specializationTopic("UMAA::MM::BaseType::RouteObjectiveType");

  ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement element;
  element.element(objective);
  element.setID(guidWith(0x01U));
  element.elementID(guidWith(0x20U));
  element.elementTimestamp(stamp);
  return element;
}

TEST(ObjectivePoolTest, IndexesByObjectiveIdAndTriggersSubscription) {
  // GIVEN: a registry watching for subscription requests
  aegis::umaa::SpecializationRegistry registry(aegis::umaa::SpecializationContext(), true);
  aegis::umaa::ObjectivePool pool(&registry);
  aegis::core::SampleMeta meta;
  meta.validData = true;

  // WHEN: an objective element lands
  pool.onSample(makeElement(0xE9U, 0xD7U), meta);

  // THEN: it is findable by OBJECTIVE id -- the id ObjectiveExecutionReport
  // joins with -- and its specialization topic was requested, which is what
  // spins up route readers before execution even starts
  const aegis::umaa::ObjectiveMeta* found = pool.find(guidText(0xE9U));
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found->name, "Survey Route Alpha");
  EXPECT_EQ(found->specializationId, guidText(0xD7U));
  ASSERT_EQ(registry.seenTopics().size(), 1U);
  EXPECT_EQ(registry.seenTopics().front(), "UMAA::MM::BaseType::RouteObjectiveType");
}

TEST(ObjectivePoolTest, DisposeRemovesThroughTheReverseKeyMap) {
  // GIVEN: a pooled objective
  aegis::umaa::ObjectivePool pool(nullptr);
  aegis::core::SampleMeta meta;
  meta.validData = true;
  pool.onSample(makeElement(0xE9U, 0xD7U), meta);
  ASSERT_EQ(pool.size(), 1U);

  // WHEN: a key-only dispose arrives -- carrying setID/elementID, NOT the
  // objectiveID, which is why the reverse map exists
  ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement keyOnly;
  keyOnly.setID(guidWith(0x01U));
  keyOnly.elementID(guidWith(0x20U));
  aegis::core::SampleMeta disposeMeta;
  disposeMeta.validData = false;
  pool.onSample(keyOnly, disposeMeta);

  // THEN: the objective is gone
  EXPECT_EQ(pool.size(), 0U);
  EXPECT_EQ(pool.find(guidText(0xE9U)), nullptr);
}
