#include "aegis/state/StateStore.hpp"

#include <gtest/gtest.h>

#include <memory>

#include "aegis/test/MockMonotonicClock.hpp"

static const uint64_t kNanosPerSecond = 1000000000ULL;

static aegis::state::VehicleId makeVehicle(uint8_t tag) {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = tag;
  return aegis::state::VehicleId(aegis::core::Guid(bytes));
}

static aegis::state::PoseSample makePose(aegis::core::flt64_t latitude, uint64_t receptionNs) {
  aegis::state::PoseSample pose;
  pose.latitudeDeg = latitude;
  pose.longitudeDeg = -80.0;
  pose.receptionMonotonicNs = receptionNs;
  return pose;
}

TEST(StateStoreTest, StartsWithAnEmptySnapshot) {
  // GIVEN: a store that has never been flushed
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  const aegis::state::StateStore store(clock);

  // WHEN: its snapshot is taken
  const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store.snapshot();

  // THEN: it is a valid empty document rather than a null pointer, so the API
  // layer never has to special-case startup
  ASSERT_TRUE(snapshot);
  EXPECT_TRUE(snapshot->vehicles.empty());
}

TEST(StateStoreTest, PublishesPoseOnlyAfterFlush) {
  // GIVEN: a store that has received a pose but not yet flushed
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x01U);
  store.applyPose(vehicle, makePose(42.0, 0U));

  // WHEN: the snapshot is taken before and after a flush
  const bool emptyBefore = store.snapshot()->vehicles.empty();
  store.flush(kNanosPerSecond);
  const std::shared_ptr<const aegis::state::MonitorSnapshot> after = store.snapshot();

  // THEN: updates are coalesced to the flush, not published per sample --
  // which is what keeps a 24 Hz feed from becoming 24 serializations a second
  EXPECT_TRUE(emptyBefore);
  ASSERT_EQ(after->vehicles.size(), 1U);
  ASSERT_EQ(after->vehicleViews.count(vehicle), 1U);
  ASSERT_TRUE(after->vehicleViews.at(vehicle)->pose.has_value());
  EXPECT_DOUBLE_EQ(after->vehicleViews.at(vehicle)->pose.value().latitudeDeg, 42.0);
}

TEST(StateStoreTest, CoalescesRepeatedPosesIntoOneSnapshot) {
  // GIVEN: a store receiving several poses between flushes
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x01U);

  // WHEN: five arrive and then one flush happens
  for (int32_t i = 0; i < 5; ++i) {
    store.applyPose(vehicle, makePose(42.0 + static_cast<double>(i), 0U));
  }
  store.flush(kNanosPerSecond);

  // THEN: only the newest survives -- last-writer-wins is correct for a live
  // display, and the intermediate values were never worth serializing
  const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store.snapshot();
  EXPECT_DOUBLE_EQ(snapshot->vehicleViews.at(vehicle)->pose.value().latitudeDeg, 46.0);
}

TEST(StateStoreTest, AdvancesSequenceOnEveryFlush) {
  // GIVEN: a flushed store
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  store.applyPose(makeVehicle(0x01U), makePose(42.0, 0U));
  store.flush(kNanosPerSecond);
  const uint64_t first = store.snapshot()->sequence;

  // WHEN: it is flushed again with no new data
  store.flush(2U * kNanosPerSecond);
  const uint64_t second = store.snapshot()->sequence;

  // THEN: the sequence still advances. It must: SSE clients key resync off it,
  // and ages have to keep moving for a vehicle that has gone quiet.
  EXPECT_GT(second, first);
}

TEST(StateStoreTest, KeepsAgesMovingForAQuietVehicle) {
  // GIVEN: a vehicle whose last pose arrived at t=1s
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x01U);
  store.applyPose(vehicle, makePose(42.0, kNanosPerSecond));
  store.flush(kNanosPerSecond);

  // WHEN: nothing further arrives and the store is flushed at t=9s
  store.flush(9U * kNanosPerSecond);
  const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store.snapshot();

  // THEN: the snapshot carries the newer instant, so age is derived rather
  // than frozen into a cached view that never gets rebuilt
  EXPECT_EQ(snapshot->monotonicNs, 9U * kNanosPerSecond);
  EXPECT_EQ(snapshot->vehicleViews.at(vehicle)->pose.value().receptionMonotonicNs, kNanosPerSecond);
}

TEST(StateStoreTest, PartitionsMultipleVehicles) {
  // GIVEN: poses from two distinct sources
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId first = makeVehicle(0x01U);
  const aegis::state::VehicleId second = makeVehicle(0x02U);

  // WHEN: both are applied and flushed
  store.applyPose(first, makePose(42.0, 0U));
  store.applyPose(second, makePose(43.0, 0U));
  store.flush(kNanosPerSecond);

  // THEN: each keeps its own state, keyed by the UMAA source identifier
  const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store.snapshot();
  ASSERT_EQ(snapshot->vehicles.size(), 2U);
  EXPECT_DOUBLE_EQ(snapshot->vehicleViews.at(first)->pose.value().latitudeDeg, 42.0);
  EXPECT_DOUBLE_EQ(snapshot->vehicleViews.at(second)->pose.value().latitudeDeg, 43.0);
}

TEST(StateStoreTest, DerivesADisplayNameWhenUmaaSuppliesNone) {
  // GIVEN: a vehicle seen for the first time
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x7fU);

  // WHEN: a pose arrives and is flushed
  store.applyPose(vehicle, makePose(42.0, 0U));
  store.flush(kNanosPerSecond);

  // THEN: it gets a readable fallback. UMAA carries no vehicle name, so
  // without this the selector would show a bare 32-character GUID.
  EXPECT_EQ(store.snapshot()->vehicleViews.at(vehicle)->displayName, "UUV-7f000000");
}

TEST(StateStoreTest, FallbackNameSurvivesAnIdentifierWithLeadingZeroBytes) {
  // GIVEN: a vehicle whose GUID carries its entropy in the trailing bytes
  aegis::core::Guid::Bytes bytes{};
  bytes[14] = 0xc0U;
  bytes[15] = 0xfeU;
  const aegis::state::VehicleId vehicle{aegis::core::Guid(bytes)};
  std::shared_ptr<aegis::test::MockMonotonicClock> clock = std::make_shared<aegis::test::MockMonotonicClock>();
  aegis::state::StateStore store(clock);

  // WHEN: it is first seen and the fallback display name is derived
  store.applyPose(vehicle, makePose(42.0, kNanosPerSecond));
  store.flush(kNanosPerSecond);

  // THEN: the name distinguishes it rather than collapsing to all zeros
  EXPECT_EQ(store.snapshot()->vehicleViews.at(vehicle)->displayName, "UUV-0000c0fe");
}

TEST(StateStoreTest, PrefersAConfiguredDisplayName) {
  // GIVEN: a vehicle with a configured alias
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x7fU);
  store.setDisplayName(vehicle, "UUV-01 \xc2\xb7 Ranger");

  // WHEN: a pose arrives and is flushed
  store.applyPose(vehicle, makePose(42.0, 0U));
  store.flush(kNanosPerSecond);

  // THEN: the alias wins over the derived fallback
  EXPECT_EQ(store.snapshot()->vehicleViews.at(vehicle)->displayName, "UUV-01 \xc2\xb7 Ranger");
}

TEST(StateStoreTest, SharesUnchangedViewsBetweenSnapshots) {
  // GIVEN: two vehicles, only one of which keeps moving
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId moving = makeVehicle(0x01U);
  const aegis::state::VehicleId quiet = makeVehicle(0x02U);
  store.applyPose(moving, makePose(42.0, 0U));
  store.applyPose(quiet, makePose(43.0, 0U));
  store.flush(kNanosPerSecond);
  const std::shared_ptr<const aegis::state::VehicleView> quietBefore = store.snapshot()->vehicleViews.at(quiet);

  // WHEN: only the moving vehicle updates and the store flushes again
  store.applyPose(moving, makePose(42.5, 0U));
  store.flush(2U * kNanosPerSecond);
  const std::shared_ptr<const aegis::state::MonitorSnapshot> after = store.snapshot();

  // THEN: the untouched view is the SAME object, not a copy. Structural
  // sharing is what makes rebuilding a snapshot every tick cheap.
  EXPECT_EQ(after->vehicleViews.at(quiet).get(), quietBefore.get());
  EXPECT_NE(after->vehicleViews.at(moving).get(), quietBefore.get());
}

TEST(StateStoreTest, IncludesHealthFromTheProvider) {
  // GIVEN: a store wired to a health provider
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  store.setHealthProvider([] {
    std::vector<aegis::health::TopicHealthRecord> records;
    aegis::health::TopicHealthRecord record;
    record.channelId = "GlobalPose";
    record.liveness = aegis::health::TopicLiveness::LIVE;
    records.push_back(record);
    return records;
  });

  // WHEN: it flushes
  store.flush(kNanosPerSecond);

  // THEN: the topic table rides along in the snapshot
  const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store.snapshot();
  ASSERT_TRUE(snapshot->health);
  ASSERT_EQ(snapshot->health->size(), 1U);
  EXPECT_EQ((*snapshot->health)[0].channelId, "GlobalPose");
}

TEST(StateStoreTest, PublishedSnapshotsAreImmutableAcrossFlushes) {
  // GIVEN: a snapshot captured by a reader
  std::shared_ptr<aegis::test::FakeMonotonicClock> clock = std::make_shared<aegis::test::FakeMonotonicClock>();
  aegis::state::StateStore store(clock);
  const aegis::state::VehicleId vehicle = makeVehicle(0x01U);
  store.applyPose(vehicle, makePose(42.0, 0U));
  store.flush(kNanosPerSecond);
  const std::shared_ptr<const aegis::state::MonitorSnapshot> held = store.snapshot();

  // WHEN: the store moves on
  store.applyPose(vehicle, makePose(99.0, 0U));
  store.flush(2U * kNanosPerSecond);

  // THEN: the held snapshot is unaffected. That is what lets the API layer
  // serialize entirely outside any lock -- the object it holds cannot change.
  EXPECT_DOUBLE_EQ(held->vehicleViews.at(vehicle)->pose.value().latitudeDeg, 42.0);
  EXPECT_DOUBLE_EQ(store.snapshot()->vehicleViews.at(vehicle)->pose.value().latitudeDeg, 99.0);
}
