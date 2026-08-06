#include "aegis/umaa/ObjectiveTracker.hpp"

#include <gtest/gtest.h>

static aegis::core::Guid makeGuid(uint8_t first) {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = first;
  return aegis::core::Guid(bytes);
}

static aegis::umaa::RawObjective makeObjective(const char* state, uint64_t receptionNs) {
  aegis::umaa::RawObjective objective;
  objective.missionId = makeGuid(0x01U);
  objective.objectiveId = makeGuid(0x02U);
  objective.taskId = makeGuid(0x03U);
  objective.stateWord = state;
  objective.receptionMonotonicNs = receptionNs;
  return objective;
}

TEST(ObjectiveTrackerTest, KeysOnTheFullTuple) {
  // GIVEN: two objectives sharing an objectiveID across different tasks
  aegis::umaa::ObjectiveTracker tracker;
  aegis::umaa::RawObjective first = makeObjective("EXECUTING", 100U);
  aegis::umaa::RawObjective second = makeObjective("QUEUED", 100U);
  second.taskId = makeGuid(0x04U);

  // WHEN: both are tracked
  tracker.upsert(first);
  tracker.upsert(second);

  // THEN: they do not alias -- objectiveID alone would have merged them
  EXPECT_EQ(tracker.all().size(), 2U);
}

TEST(ObjectiveTrackerTest, EvictsTerminalStatesAfterTheGracePeriod) {
  // GIVEN: a COMPLETED objective and an EXECUTING one, both old
  aegis::umaa::ObjectiveTracker tracker;
  tracker.upsert(makeObjective("COMPLETED", 1000U));
  aegis::umaa::RawObjective running = makeObjective("EXECUTING", 1000U);
  running.taskId = makeGuid(0x05U);
  tracker.upsert(running);

  // WHEN: eviction runs far past the grace period
  tracker.evictTerminal(100ULL * 1000000000ULL, 60ULL * 1000000000ULL);

  // THEN: the completed one leaves (memory stays bounded without a mission
  // planner's cooperation), the running one stays
  ASSERT_EQ(tracker.all().size(), 1U);
  EXPECT_EQ(tracker.all().begin()->second.stateWord, "EXECUTING");
}

TEST(ObjectiveTrackerTest, RemoveByKeyRoutesDisposes) {
  // GIVEN: one tracked objective
  aegis::umaa::ObjectiveTracker tracker;
  tracker.upsert(makeObjective("EXECUTING", 100U));
  const uint64_t versionBefore = tracker.version();

  // WHEN: a dispose arrives with the same 4-part key
  tracker.removeByKey(makeGuid(0x01U), makeGuid(0x02U), makeGuid(0x03U));

  // THEN: it is gone and the version moved so the composer recomposes
  EXPECT_TRUE(tracker.all().empty());
  EXPECT_GT(tracker.version(), versionBefore);
}
