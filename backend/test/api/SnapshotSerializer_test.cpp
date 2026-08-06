#include "aegis/api/SnapshotSerializer.hpp"

#include <gtest/gtest.h>

#include <string>

static const uint64_t kNanosPerSecond = 1000000000ULL;

static aegis::state::VehicleId makeVehicle() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0x7fU;
  bytes[1] = 0x3aU;
  return aegis::state::VehicleId(aegis::core::Guid(bytes));
}

static aegis::state::MonitorSnapshot makeSnapshot(bool withOptionals) {
  aegis::state::MonitorSnapshot snapshot;
  snapshot.sequence = 42U;
  snapshot.generatedEpochNs = 1754408541123456789LL;
  snapshot.monotonicNs = 5U * kNanosPerSecond;

  const aegis::state::VehicleId vehicle = makeVehicle();
  std::shared_ptr<aegis::state::VehicleView> view =
      std::make_shared<aegis::state::VehicleView>();
  view->vehicle = vehicle;
  view->displayName = "UUV-01";

  aegis::state::PoseSample pose;
  pose.receptionMonotonicNs = 4U * kNanosPerSecond;
  pose.sourceEpochNs = 1754408541000000000LL;
  pose.latitudeDeg = 42.2185140123;
  pose.longitudeDeg = -80.0651710456;
  pose.yawDeg = 64.239;
  pose.courseDeg = 66.101;
  pose.rollDeg = -0.0637;
  pose.pitchDeg = -5.561;
  if (withOptionals) {
    pose.depthMeters = 0.74;
    pose.altitudeAboveFloorMeters = 17.31;
  }
  view->pose = pose;

  snapshot.vehicles.push_back(vehicle);
  snapshot.vehicleViews[vehicle] = view;
  return snapshot;
}

TEST(SnapshotSerializerTest, EmitsPerFieldPrecision) {
  // GIVEN: a snapshot with a high-precision latitude and a coarse roll
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: it is serialized
  const std::string json =
      aegis::api::serializeSnapshot(snapshot, makeVehicle());

  // THEN: latitude keeps 7 places and angles keep 2, in the same document
  EXPECT_NE(json.find("\"lat\":42.218514"), std::string::npos);
  EXPECT_NE(json.find("\"roll\":-0.06"), std::string::npos);
  EXPECT_NE(json.find("\"pitch\":-5.56"), std::string::npos);
}

TEST(SnapshotSerializerTest, OmitsAbsentOptionalsRatherThanZeroFilling) {
  // GIVEN: a vehicle publishing neither depth nor altitude
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(false);

  // WHEN: it is serialized
  const std::string json =
      aegis::api::serializeSnapshot(snapshot, makeVehicle());

  // THEN: the keys are absent entirely. A zero would be indistinguishable from
  // a real reading of zero metres, and the UI must render an em dash.
  EXPECT_EQ(json.find("\"depth\""), std::string::npos);
  EXPECT_EQ(json.find("\"alt\""), std::string::npos);
}

TEST(SnapshotSerializerTest, KeepsHeadingAndCourseDistinct) {
  // GIVEN: a pose whose heading and course differ, as in any crab angle
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: it is serialized
  const std::string json =
      aegis::api::serializeSnapshot(snapshot, makeVehicle());

  // THEN: both appear, so the console can show heading without silently
  // substituting course
  EXPECT_NE(json.find("\"hdgTrue\":64.24"), std::string::npos);
  EXPECT_NE(json.find("\"course\":66.1"), std::string::npos);
}

TEST(SnapshotSerializerTest, DerivesPoseAgeFromTheSnapshotInstant) {
  // GIVEN: a pose received at t=4s in a snapshot built at t=5s
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: it is serialized
  const std::string json =
      aegis::api::serializeSnapshot(snapshot, makeVehicle());

  // THEN: age is one second, computed at serialization rather than stored
  EXPECT_NE(json.find("\"ageMs\":1000"), std::string::npos);
}

TEST(SnapshotSerializerTest, WritesTickPoseAsAPositionalArray) {
  // GIVEN: a populated snapshot
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: a tick frame is serialized
  const std::string json = aegis::api::serializeTick(snapshot, makeVehicle());

  // THEN: pose is an array, not an object. Positional saves about 120 bytes a
  // frame, which at 24 Hz is roughly 23 kbit/s per connected developer.
  EXPECT_NE(json.find("\"p\":[42.218514,-80.065171,64.24,66.1,0.74,17.31,"
                      "-0.06,-5.56,64.24,1000]"),
            std::string::npos);
}

TEST(SnapshotSerializerTest, HoldsPositionalSlotsWithNullForAbsentOptionals) {
  // GIVEN: a snapshot with no depth or altitude
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(false);

  // WHEN: a tick frame is serialized
  const std::string json = aegis::api::serializeTick(snapshot, makeVehicle());

  // THEN: the slots are null, NOT omitted. Omitting would shift every later
  // index and silently mis-bind the client's poseOrder mapping.
  EXPECT_NE(json.find("64.24,66.1,null,null,-0.06"), std::string::npos);
}

TEST(SnapshotSerializerTest, EmitsNullPoseForAnUnknownVehicle) {
  // GIVEN: a snapshot that does not contain the requested vehicle
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);
  aegis::core::Guid::Bytes otherBytes{};
  otherBytes[0] = 0x99U;
  const aegis::core::Guid otherGuid(otherBytes);
  const aegis::state::VehicleId unknown(otherGuid);

  // WHEN: a tick frame is serialized for it
  const std::string json = aegis::api::serializeTick(snapshot, unknown);

  // THEN: it is valid JSON with a null pose rather than a malformed document
  EXPECT_NE(json.find("\"p\":null"), std::string::npos);
}

TEST(SnapshotSerializerTest, ReportsVehicleStatusFromPoseAge) {
  // GIVEN: a snapshot whose only pose is one second old
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: the vehicle list is serialized
  const std::string json = aegis::api::serializeVehicleList(snapshot);

  // THEN: the vehicle reads ACTIVE and carries its canonical identifier
  EXPECT_NE(json.find("\"status\":\"ACTIVE\""), std::string::npos);
  EXPECT_NE(json.find("7f3a0000-0000-0000-0000-000000000000"),
            std::string::npos);
}

TEST(SnapshotSerializerTest, ReportsStaleForAnOldPose) {
  // GIVEN: a snapshot built long after the last pose
  aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);
  snapshot.monotonicNs = 30U * kNanosPerSecond;

  // WHEN: the vehicle list is serialized
  const std::string json = aegis::api::serializeVehicleList(snapshot);

  // THEN: the selector can grey it out rather than implying live telemetry
  EXPECT_NE(json.find("\"status\":\"STALE\""), std::string::npos);
}

TEST(SnapshotSerializerTest, OmitsTopicAgeWhenNothingHasEverArrived) {
  // GIVEN: a health table with a topic that has never received a sample
  aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);
  std::vector<aegis::health::TopicHealthRecord> records;
  aegis::health::TopicHealthRecord record;
  record.channelId = "SASConfig";
  record.liveness = aegis::health::TopicLiveness::NEVER_SEEN;
  records.push_back(record);
  snapshot.health =
      std::make_shared<const std::vector<aegis::health::TopicHealthRecord>>(
          records);

  // WHEN: health is serialized
  const std::string json = aegis::api::serializeHealth(snapshot);

  // THEN: ageMs is omitted and the row is flagged stale, which is exactly the
  // red em dash the design specifies
  EXPECT_EQ(json.find("\"ageMs\""), std::string::npos);
  EXPECT_NE(json.find("\"liveness\":\"NEVER_SEEN\""), std::string::npos);
  EXPECT_NE(json.find("\"stale\":true"), std::string::npos);
}

TEST(SnapshotSerializerTest, SurfacesIncompatibleQosOnlyWhenItHappened) {
  // GIVEN: one topic with a QoS mismatch and one without
  aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);
  std::vector<aegis::health::TopicHealthRecord> records;
  aegis::health::TopicHealthRecord healthy;
  healthy.channelId = "GlobalPose";
  healthy.liveness = aegis::health::TopicLiveness::LIVE;
  records.push_back(healthy);
  aegis::health::TopicHealthRecord mismatched;
  mismatched.channelId = "Speed";
  mismatched.liveness =
      aegis::health::TopicLiveness::WRITER_PRESENT_NOT_MATCHED;
  mismatched.incompatibleQosCount = 3;
  mismatched.lastIncompatibleQosPolicyId = 11;
  records.push_back(mismatched);
  snapshot.health =
      std::make_shared<const std::vector<aegis::health::TopicHealthRecord>>(
          records);

  // WHEN: health is serialized
  const std::string json = aegis::api::serializeHealth(snapshot);

  // THEN: the offending policy id rides along for the tooltip, and the
  // fresh/total counts distinguish the two rows
  EXPECT_NE(json.find("\"incompatibleQosPolicy\":11"), std::string::npos);
  EXPECT_NE(json.find("\"liveness\":\"WRITER_PRESENT_NOT_MATCHED\""),
            std::string::npos);
  EXPECT_NE(json.find("\"fresh\":1"), std::string::npos);
  EXPECT_NE(json.find("\"total\":2"), std::string::npos);
}

TEST(SnapshotSerializerTest, DeclaresChannelOrderInHello) {
  // GIVEN: any snapshot
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: a hello frame is serialized
  const std::string json =
      aegis::api::serializeHello(snapshot, "s_1", 20, 10000);

  // THEN: it declares both positional orders. The client binds by these and
  // never by a hardcoded index, which is what lets the backend add a channel
  // without a frontend deploy.
  EXPECT_NE(json.find("\"poseOrder\":[\"lat\",\"lon\",\"hdgTrue\""),
            std::string::npos);
  EXPECT_NE(json.find("\"channelOrder\":[\"roll\",\"pitch\",\"yaw\""),
            std::string::npos);
  EXPECT_NE(json.find("\"heave\""), std::string::npos);
}

TEST(SnapshotSerializerTest, PublishesAllThirteenChannelsInConfig) {
  // WHEN: the config document is serialized
  const std::string json = aegis::api::serializeConfig(20, 10000, 32);

  // THEN: every channel carries its index, units and precision, so the client
  // owns presentation while the server owns identity and order
  EXPECT_NE(json.find("\"i\":12,\"id\":\"heave\""), std::string::npos);
  EXPECT_NE(json.find("\"label\":\"Speed over ground\""), std::string::npos);
  EXPECT_NE(json.find("\"unit\":\"deg/s\""), std::string::npos);
}

TEST(SnapshotSerializerTest, StampsEveryDocumentWithTheApiVersion) {
  // GIVEN: any snapshot
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot(true);

  // WHEN: each document type is serialized
  // THEN: all carry "v", so a mismatched client fails on the first frame
  // rather than silently mis-rendering
  EXPECT_NE(
      aegis::api::serializeSnapshot(snapshot, makeVehicle()).find("\"v\":1"),
      std::string::npos);
  EXPECT_NE(aegis::api::serializeTick(snapshot, makeVehicle()).find("\"v\":1"),
            std::string::npos);
  EXPECT_NE(aegis::api::serializeHealth(snapshot).find("\"v\":1"),
            std::string::npos);
  EXPECT_NE(aegis::api::serializeVehicleList(snapshot).find("\"v\":1"),
            std::string::npos);
  EXPECT_NE(aegis::api::serializeConfig(20, 10000, 32).find("\"v\":1"),
            std::string::npos);
}
