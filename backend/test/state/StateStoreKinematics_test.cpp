#include <gtest/gtest.h>

#include <limits>
#include <memory>

#include "aegis/state/StateStore.hpp"
#include "aegis/test/MockMonotonicClock.hpp"

static const uint64_t kMilliNs = 1000000ULL;

static aegis::state::VehicleId makeVehicle() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0x7fU;
  bytes[15] = 0xaaU;
  return aegis::state::VehicleId(aegis::core::Guid(bytes));
}

static aegis::state::PoseSample makePose(uint64_t receptionNs) {
  aegis::state::PoseSample pose;
  pose.receptionMonotonicNs = receptionNs;
  pose.rollDeg = 0.0;
  pose.pitchDeg = 0.0;
  pose.yawDeg = 90.0;
  pose.depthMeters = 7.5;
  pose.altitudeAboveFloorMeters = 10.4;
  return pose;
}

static aegis::state::VelocitySample makeVelocity(uint64_t receptionNs) {
  aegis::state::VelocitySample velocity;
  velocity.receptionMonotonicNs = receptionNs;
  velocity.northMps = 1.0;
  velocity.eastMps = 0.0;
  velocity.downMps = 0.0;
  velocity.rollRateDps = 0.2;
  velocity.pitchRateDps = -0.4;
  velocity.yawRateDps = 1.1;
  return velocity;
}

static std::shared_ptr<aegis::state::StateStore> makeStore() {
  aegis::state::StateStoreConfig config;
  config.channelCapacity = 16U;
  config.derivedMaxSkewMs = 100;
  return std::make_shared<aegis::state::StateStore>(std::make_shared<aegis::test::FakeMonotonicClock>(), config);
}

static const aegis::state::VehicleView& viewOf(const aegis::state::StateStore& store,
                                               const aegis::state::VehicleId& vehicle) {
  return *store.snapshot()->vehicleViews.at(vehicle);
}

TEST(StateStoreKinematicsTest, PoseAppendsAttitudeAndDepthChannels) {
  // GIVEN: a store and one pose with depth and altitude present
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();

  // WHEN: the pose is applied and published
  store->applyPose(vehicle, makePose(1000U * kMilliNs));
  store->flush(1001U * kMilliNs);

  // THEN: roll/pitch/yaw/depth/altitude rings each hold one sample, and the
  // latest-value slots are engaged for the wire's c[] array
  const std::shared_ptr<aegis::state::ChannelStore> channels = store->channelStore();
  EXPECT_EQ(channels->lastSequence(vehicle, aegis::state::channel::kRoll), 1U);
  EXPECT_EQ(channels->lastSequence(vehicle, aegis::state::channel::kYaw), 1U);
  EXPECT_EQ(channels->lastSequence(vehicle, aegis::state::channel::kDepth), 1U);
  EXPECT_EQ(channels->lastSequence(vehicle, aegis::state::channel::kAltitude), 1U);
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  ASSERT_TRUE(view.latestChannels[aegis::state::channel::kYaw].has_value());
  EXPECT_FLOAT_EQ(view.latestChannels[aegis::state::channel::kYaw].value().value, 90.0F);
}

TEST(StateStoreKinematicsTest, AbsentSpeedOptionalsLeaveGapsNotZeros) {
  // GIVEN: a speed report carrying no data fields at all
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();
  aegis::state::SpeedSample speed;
  speed.receptionMonotonicNs = 1000U * kMilliNs;

  // WHEN: it is applied and published
  store->applySpeed(vehicle, speed);
  store->flush(1001U * kMilliNs);

  // THEN: nothing was appended and the latest slots stay disengaged -- a gap,
  // never a plausible zero
  EXPECT_EQ(store->channelStore()->lastSequence(vehicle, aegis::state::channel::kSog), 0U);
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  EXPECT_FALSE(view.latestChannels[aegis::state::channel::kSog].has_value());
  EXPECT_FALSE(view.latestChannels[aegis::state::channel::kStw].has_value());
}

TEST(StateStoreKinematicsTest, DerivesBodyFrameWhenPoseIsFresh) {
  // GIVEN: a pose (nose east) and a velocity 50 ms later, inside the guard
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();
  store->applyPose(vehicle, makePose(1000U * kMilliNs));

  // WHEN: a northbound velocity arrives
  store->applyVelocity(vehicle, makeVelocity(1050U * kMilliNs));
  store->flush(1051U * kMilliNs);

  // THEN: surge/sway/heave are derived -- nose east + north motion = -1 sway
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  ASSERT_TRUE(view.latestChannels[aegis::state::channel::kSway].has_value());
  EXPECT_NEAR(view.latestChannels[aegis::state::channel::kSway].value().value, -1.0F, 1e-6);
  EXPECT_NEAR(view.latestChannels[aegis::state::channel::kSurge].value().value, 0.0F, 1e-6);
  EXPECT_EQ(store->channelStore()->lastSequence(vehicle, aegis::state::channel::kSurge), 1U);
}

TEST(StateStoreKinematicsTest, StalePoseMakesDerivedChannelsAGap) {
  // GIVEN: a pose and a velocity 200 ms later, outside the 100 ms guard
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();
  store->applyPose(vehicle, makePose(1000U * kMilliNs));
  store->applyVelocity(vehicle, makeVelocity(1050U * kMilliNs));

  // WHEN: a later velocity arrives with no fresher pose
  store->applyVelocity(vehicle, makeVelocity(1300U * kMilliNs));
  store->flush(1301U * kMilliNs);

  // THEN: the earlier derived values are cleared, not frozen -- a body frame
  // computed against a stale attitude would simply be wrong -- and no new
  // ring sample was appended
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  EXPECT_FALSE(view.latestChannels[aegis::state::channel::kSurge].has_value());
  EXPECT_FALSE(view.latestChannels[aegis::state::channel::kSway].has_value());
  EXPECT_FALSE(view.latestChannels[aegis::state::channel::kHeave].has_value());
  EXPECT_EQ(store->channelStore()->lastSequence(vehicle, aegis::state::channel::kSurge), 1U);
  // The measured rates keep flowing regardless.
  EXPECT_EQ(store->channelStore()->lastSequence(vehicle, aegis::state::channel::kYawRate), 2U);
}

TEST(StateStoreKinematicsTest, KinematicsDoNotBumpStateSeq) {
  // GIVEN: a store receiving only kinematics
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();

  // WHEN: pose and velocity churn through several flushes
  store->applyPose(vehicle, makePose(1000U * kMilliNs));
  store->flush(1001U * kMilliNs);
  store->applyVelocity(vehicle, makeVelocity(1050U * kMilliNs));
  store->flush(1051U * kMilliNs);

  // THEN: stateSeq stays put -- the SSE state event only fires for the
  // low-rate document, never per telemetry sample
  EXPECT_EQ(viewOf(*store, vehicle).stateSeq, 0U);
}

TEST(StateStoreKinematicsTest, PayloadReportsBumpStateSeqOncePerFlush) {
  // GIVEN: a payload status and config arriving between two flushes
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();
  aegis::core::Guid::Bytes serviceBytes{};
  serviceBytes[15] = 0x5aU;
  const aegis::core::Guid service(serviceBytes);

  aegis::state::SasStatusSample status;
  status.state = "ACTIVE";
  status.receptionMonotonicNs = 1000U * kMilliNs;
  aegis::state::SasConfigSample config;
  config.nameUri = "uri://sas/hf";
  config.autoOffMode = "DEACTIVATE";

  // WHEN: both arrive before one flush, then nothing changes before a second
  store->applySasStatus(vehicle, service, status);
  store->applySasConfig(vehicle, service, config);
  store->flush(1001U * kMilliNs);
  const uint64_t afterChange = viewOf(*store, vehicle).stateSeq;
  store->flush(1002U * kMilliNs);
  const uint64_t afterQuiet = viewOf(*store, vehicle).stateSeq;

  // THEN: one bump for the change, none for the quiet flush, and the two
  // streams merged into one payload entry
  EXPECT_EQ(afterChange, 1U);
  EXPECT_EQ(afterQuiet, 1U);
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  ASSERT_TRUE(view.payloads != nullptr);
  ASSERT_EQ(view.payloads->size(), 1U);
  EXPECT_EQ(view.payloads->front().state, "ACTIVE");
  ASSERT_TRUE(view.payloads->front().nameUri.has_value());
  EXPECT_EQ(view.payloads->front().nameUri.value(), "uri://sas/hf");
}

TEST(StateStoreKinematicsTest, FeaturesAndObjectivesReplaceWholesale) {
  // GIVEN: a composed feature and objective set
  const std::shared_ptr<aegis::state::StateStore> store = makeStore();
  const aegis::state::VehicleId vehicle = makeVehicle();
  std::vector<aegis::state::RenderableFeature> features(1U);
  features.front().id = "feature-1";
  features.front().decoded = true;
  std::vector<aegis::state::ObjectiveState> objectives(1U);
  objectives.front().state = "EXECUTING";

  // WHEN: they are applied and published
  store->applyFeatures(vehicle, features);
  store->applyObjectives(vehicle, objectives);
  store->flush(1001U * kMilliNs);

  // THEN: the view carries them and stateSeq moved once
  const aegis::state::VehicleView& view = viewOf(*store, vehicle);
  ASSERT_TRUE(view.features != nullptr);
  EXPECT_EQ(view.features->front().id, "feature-1");
  ASSERT_TRUE(view.objectives != nullptr);
  EXPECT_EQ(view.objectives->front().state, "EXECUTING");
  EXPECT_EQ(view.stateSeq, 1U);
}
