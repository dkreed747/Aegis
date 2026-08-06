#include "aegis/health/DiscoveryInventory.hpp"

#include <gtest/gtest.h>

#include "aegis/health/HealthRegistry.hpp"

static aegis::health::WriterIdentity makeWriter(const char* guid, const char* topic) {
  aegis::health::WriterIdentity writer;
  writer.guid = guid;
  writer.topicName = topic;
  writer.typeName = "SomeType";
  writer.firstSeenMonotonicNs = 100U;
  writer.lastSeenMonotonicNs = 100U;
  return writer;
}

TEST(DiscoveryInventoryTest, CountsWritersPerTopic) {
  // GIVEN: two writers on one topic and one on another
  aegis::health::DiscoveryInventory inventory;
  inventory.upsert(makeWriter("g-1", "TopicA"));
  inventory.upsert(makeWriter("g-2", "TopicA"));
  inventory.upsert(makeWriter("g-3", "TopicB"));

  // WHEN/THEN: counts are per topic and unknown topics read zero
  EXPECT_EQ(inventory.writerCountFor("TopicA"), 2);
  EXPECT_EQ(inventory.writerCountFor("TopicB"), 1);
  EXPECT_EQ(inventory.writerCountFor("TopicC"), 0);
}

TEST(DiscoveryInventoryTest, UpsertRefreshesButKeepsFirstSeen) {
  // GIVEN: a writer seen at t=100
  aegis::health::DiscoveryInventory inventory;
  inventory.upsert(makeWriter("g-1", "TopicA"));

  // WHEN: the same GUID is re-announced later
  aegis::health::WriterIdentity again = makeWriter("g-1", "TopicA");
  again.lastSeenMonotonicNs = 500U;
  inventory.upsert(again);

  // THEN: still one writer, first-seen preserved, last-seen refreshed
  EXPECT_EQ(inventory.writerCountFor("TopicA"), 1);
  const std::vector<aegis::health::WriterIdentity> writers = inventory.writersFor("TopicA");
  ASSERT_EQ(writers.size(), 1U);
  EXPECT_EQ(writers.front().firstSeenMonotonicNs, 100U);
  EXPECT_EQ(writers.front().lastSeenMonotonicNs, 500U);
}

TEST(DiscoveryInventoryTest, RemovalByGuidNeedsNoTopicName) {
  // GIVEN: a discovered writer -- disposes carry only the key
  aegis::health::DiscoveryInventory inventory;
  inventory.upsert(makeWriter("g-1", "TopicA"));

  // WHEN: it is removed by GUID alone
  inventory.removeByGuid("g-1");

  // THEN: the topic count drops, which is exactly what a departed writer means
  EXPECT_EQ(inventory.writerCountFor("TopicA"), 0);
  EXPECT_EQ(inventory.size(), 0U);
}

TEST(DiscoveryInventoryTest, RegistrySynthesizesRowsForUnconfiguredTopics) {
  // GIVEN: an inventory holding a topic no recorder covers
  aegis::health::DiscoveryInventory inventory;
  inventory.upsert(makeWriter("g-9", "UMAA::SO::LogReport::LogReportType"));
  const aegis::health::HealthRegistry registry;

  // WHEN: the table is snapshotted with unconfigured reporting on
  const std::vector<aegis::health::TopicHealthRecord> records = registry.snapshotAll(1000U, &inventory, true);

  // THEN: the stray writer surfaces as a configured:false LIVE row -- this is
  // the tripwire that catches an accidental in-process LogReport publisher
  ASSERT_EQ(records.size(), 1U);
  EXPECT_FALSE(records.front().configured);
  EXPECT_EQ(records.front().topicName, "UMAA::SO::LogReport::LogReportType");
  EXPECT_EQ(records.front().discoveredWriterCount, 1);
  EXPECT_EQ(records.front().liveness, aegis::health::TopicLiveness::LIVE);
}

TEST(DiscoveryInventoryTest, RegistryLeavesUnconfiguredOutWhenDisabled) {
  // GIVEN: the same stray writer
  aegis::health::DiscoveryInventory inventory;
  inventory.upsert(makeWriter("g-9", "SomeTopic"));
  const aegis::health::HealthRegistry registry;

  // WHEN: unconfigured reporting is off
  const std::vector<aegis::health::TopicHealthRecord> records = registry.snapshotAll(1000U, &inventory, false);

  // THEN: no synthesized rows
  EXPECT_TRUE(records.empty());
}
