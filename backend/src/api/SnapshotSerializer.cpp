#include "aegis/api/SnapshotSerializer.hpp"

#include "aegis/api/StateDocSerializer.hpp"
#include "aegis/core/JsonWriter.hpp"
#include "aegis/health/FreshnessPolicy.hpp"
#include "aegis/state/ChannelCatalog.hpp"

static const aegis::core::flt64_t kNanosPerSecond = 1000000000.0;
static const int64_t kNanosPerMilli = 1000000LL;

static const uint8_t kDegreesPrecision = 7U;
static const uint8_t kAnglePrecision = 2U;
static const uint8_t kMetersPrecision = 2U;

// The 13 channels live in state/ChannelCatalog, shared with the store's
// append indices, so hello.channelOrder cannot drift from the data it names.

// Nine slots: attitude yaw IS the design's "Heading °T", so hdgTrue carries
// it and a separate yaw slot would be the same number twice.
static const char* kPoseOrder[] = {"lat", "lon", "hdgTrue", "course", "depth", "alt", "roll", "pitch", "ageMs"};
static const std::size_t kPoseFieldCount = 9U;

static int64_t toMillis(int64_t nanos) { return nanos / kNanosPerMilli; }

static aegis::core::flt64_t poseAgeSeconds(const aegis::state::MonitorSnapshot& snapshot,
                                           const aegis::state::PoseSample& pose) {
  if (snapshot.monotonicNs <= pose.receptionMonotonicNs) {
    return 0.0;
  }
  return static_cast<aegis::core::flt64_t>(snapshot.monotonicNs - pose.receptionMonotonicNs) / kNanosPerSecond;
}

static void writePoseObject(aegis::core::JsonWriter* writer, const aegis::state::MonitorSnapshot& snapshot,
                            const aegis::state::PoseSample& pose) {
  writer->beginObject();
  writer->key("tMs");
  writer->writeInt(toMillis(pose.sourceEpochNs));
  writer->key("lat");
  writer->writeNumber(pose.latitudeDeg, kDegreesPrecision);
  writer->key("lon");
  writer->writeNumber(pose.longitudeDeg, kDegreesPrecision);
  writer->key("hdgTrue");
  writer->writeNumber(pose.yawDeg, kAnglePrecision);
  writer->key("course");
  writer->writeNumber(pose.courseDeg, kAnglePrecision);
  writer->key("roll");
  writer->writeNumber(pose.rollDeg, kAnglePrecision);
  writer->key("pitch");
  writer->writeNumber(pose.pitchDeg, kAnglePrecision);
  // Absent optionals are OMITTED, never zero-filled: the UI must be able to
  // render an em dash for a field the vehicle does not publish.
  if (pose.depthMeters.has_value()) {
    writer->key("depth");
    writer->writeNumber(pose.depthMeters.value(), kMetersPrecision);
  }
  if (pose.altitudeAboveFloorMeters.has_value()) {
    writer->key("alt");
    writer->writeNumber(pose.altitudeAboveFloorMeters.value(), kMetersPrecision);
  }
  writer->key("ageMs");
  writer->writeInt(static_cast<int64_t>(poseAgeSeconds(snapshot, pose) * 1000.0));
  writer->endObject();
}

//! Latest value per channel, all 13 always, in channelOrder. Null means
//! never-seen, or a failed derived-channel pairing. Every session at the same
//! tick gets byte-identical frames, which is what makes the shared tick cache
//! possible.
static void writeChannelsArray(aegis::core::JsonWriter* writer, const aegis::state::VehicleView& view) {
  writer->key("c");
  writer->beginArray();
  for (uint32_t i = 0U; i < aegis::state::channel::kCount; ++i) {
    if (view.latestChannels[i].has_value()) {
      writer->writeNumber(static_cast<aegis::core::flt64_t>(view.latestChannels[i].value().value), kAnglePrecision);
    } else {
      writer->writeNull();
    }
  }
  writer->endArray();
}

static void writeHealthArray(aegis::core::JsonWriter* writer, const aegis::state::MonitorSnapshot& snapshot) {
  writer->key("health");
  writer->beginObject();
  int32_t fresh = 0;
  int32_t total = 0;
  if (snapshot.health) {
    for (std::size_t i = 0U; i < snapshot.health->size(); ++i) {
      ++total;
      if ((*snapshot.health)[i].liveness == aegis::health::TopicLiveness::LIVE) {
        ++fresh;
      }
    }
  }
  writer->key("fresh");
  writer->writeInt(fresh);
  writer->key("total");
  writer->writeInt(total);
  writer->key("topics");
  writer->beginArray();
  if (snapshot.health) {
    for (std::size_t i = 0U; i < snapshot.health->size(); ++i) {
      const aegis::health::TopicHealthRecord& record = (*snapshot.health)[i];
      writer->beginObject();
      writer->key("id");
      writer->writeString(record.channelId);
      writer->key("topic");
      writer->writeString(record.topicName);
      writer->key("type");
      writer->writeString(record.typeName);
      writer->key("configured");
      writer->writeBool(record.configured);
      writer->key("liveness");
      writer->writeString(aegis::health::toString(record.liveness));
      writer->key("stale");
      writer->writeBool(record.liveness != aegis::health::TopicLiveness::LIVE);
      const aegis::core::flt64_t age = aegis::health::ageSeconds(record, snapshot.monotonicNs);
      // Omitted rather than null when nothing has ever arrived; the UI shows
      // a red em dash for exactly that case.
      if (age >= 0.0) {
        writer->key("ageMs");
        writer->writeInt(static_cast<int64_t>(age * 1000.0));
      }
      writer->key("writers");
      writer->writeInt(record.matchedWriterCount);
      writer->key("aliveWriters");
      writer->writeInt(record.aliveWriterCount);
      writer->key("discoveredWriters");
      writer->writeInt(record.discoveredWriterCount);
      writer->key("samples");
      writer->writeUInt(record.sampleCount);
      writer->key("lost");
      writer->writeInt(record.sampleLostCount);
      if (record.incompatibleQosCount > 0) {
        writer->key("incompatibleQos");
        writer->writeInt(record.incompatibleQosCount);
        writer->key("incompatibleQosPolicy");
        writer->writeInt(record.lastIncompatibleQosPolicyId);
      }
      writer->endObject();
    }
  }
  writer->endArray();
  writer->endObject();
}

namespace aegis::api {

const int32_t kApiVersion = 1;

std::string serializeVehicleList(const state::MonitorSnapshot& snapshot) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("tMs");
  writer.writeInt(toMillis(snapshot.generatedEpochNs));
  writer.key("vehicles");
  writer.beginArray();
  for (std::size_t i = 0U; i < snapshot.vehicles.size(); ++i) {
    const state::VehicleId& vehicle = snapshot.vehicles[i];
    auto found = snapshot.vehicleViews.find(vehicle);
    writer.beginObject();
    writer.key("id");
    writer.writeString(vehicle.text());
    writer.key("parentId");
    writer.writeString(vehicle.parentId().toString());
    if (found != snapshot.vehicleViews.end()) {
      writer.key("name");
      writer.writeString(found->second->displayName);
      const bool hasPose = found->second->pose.has_value();
      writer.key("status");
      if (!hasPose) {
        writer.writeString("OFFLINE");
      } else {
        const core::flt64_t age = poseAgeSeconds(snapshot, found->second->pose.value());
        writer.writeString((age > 5.0) ? "STALE" : "ACTIVE");
      }
    }
    writer.endObject();
  }
  writer.endArray();
  writer.endObject();
  return out;
}

std::string serializeSnapshot(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("tMs");
  writer.writeInt(toMillis(snapshot.generatedEpochNs));
  writer.key("seq");
  writer.writeUInt(snapshot.sequence);

  auto found = snapshot.vehicleViews.find(vehicle);
  writer.key("vehicle");
  writer.beginObject();
  writer.key("id");
  writer.writeString(vehicle.text());
  if (found != snapshot.vehicleViews.end()) {
    writer.key("name");
    writer.writeString(found->second->displayName);
  }
  writer.endObject();

  if ((found != snapshot.vehicleViews.end()) && found->second->pose.has_value()) {
    writer.key("pose");
    writePoseObject(&writer, snapshot, found->second->pose.value());
  }
  if (found != snapshot.vehicleViews.end()) {
    writeChannelsArray(&writer, *found->second);
    // The snapshot carries the same low-rate content as the SSE state event,
    // plus its stateSeq, so a reconnecting client can discard state events
    // that raced the refetch.
    writer.key("stateSeq");
    writer.writeUInt(found->second->stateSeq);
    writeStateContent(&writer, snapshot, *found->second);
  }

  writeHealthArray(&writer, snapshot);
  writer.endObject();
  return out;
}

std::string serializeTick(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("t");
  writer.writeInt(toMillis(snapshot.generatedEpochNs));
  writer.key("seq");
  writer.writeUInt(snapshot.sequence);

  auto found = snapshot.vehicleViews.find(vehicle);
  writer.key("p");
  if ((found != snapshot.vehicleViews.end()) && found->second->pose.has_value()) {
    const state::PoseSample& pose = found->second->pose.value();
    writer.beginArray();
    writer.writeNumber(pose.latitudeDeg, kDegreesPrecision);
    writer.writeNumber(pose.longitudeDeg, kDegreesPrecision);
    writer.writeNumber(pose.yawDeg, kAnglePrecision);
    writer.writeNumber(pose.courseDeg, kAnglePrecision);
    if (pose.depthMeters.has_value()) {
      writer.writeNumber(pose.depthMeters.value(), kMetersPrecision);
    } else {
      writer.writeNull();
    }
    if (pose.altitudeAboveFloorMeters.has_value()) {
      writer.writeNumber(pose.altitudeAboveFloorMeters.value(), kMetersPrecision);
    } else {
      writer.writeNull();
    }
    writer.writeNumber(pose.rollDeg, kAnglePrecision);
    writer.writeNumber(pose.pitchDeg, kAnglePrecision);
    writer.writeInt(static_cast<int64_t>(poseAgeSeconds(snapshot, pose) * 1000.0));
    writer.endArray();
  } else {
    writer.writeNull();
  }
  if (found != snapshot.vehicleViews.end()) {
    writeChannelsArray(&writer, *found->second);
  }
  writer.endObject();
  return out;
}

std::string serializeHealth(const state::MonitorSnapshot& snapshot) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("seq");
  writer.writeUInt(snapshot.sequence);
  writeHealthArray(&writer, snapshot);
  writer.endObject();
  return out;
}

std::string serializeHello(const state::MonitorSnapshot& snapshot, const std::string& sessionId, int32_t tickHz,
                           int32_t heartbeatMs) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("sessionId");
  writer.writeString(sessionId);
  writer.key("tMs");
  writer.writeInt(toMillis(snapshot.generatedEpochNs));
  writer.key("seq");
  writer.writeUInt(snapshot.sequence);
  writer.key("tickHz");
  writer.writeInt(tickHz);
  writer.key("heartbeatMs");
  writer.writeInt(heartbeatMs);
  writer.key("mode");
  writer.writeString("live");
  writer.key("poseOrder");
  writer.beginArray();
  for (std::size_t i = 0U; i < kPoseFieldCount; ++i) {
    writer.writeString(kPoseOrder[i]);
  }
  writer.endArray();
  writer.key("channelOrder");
  writer.beginArray();
  for (uint32_t i = 0U; i < state::channel::kCount; ++i) {
    writer.writeString(state::channelInfo(i).id);
  }
  writer.endArray();
  writer.endObject();
  return out;
}

std::string serializeConfig(int32_t tickHz, int32_t heartbeatMs, int32_t maxSessions,
                            const std::vector<ApiTopicInfo>& topics, const std::vector<std::string>& registered,
                            const std::vector<std::string>& seen) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);

  writer.key("capabilities");
  writer.beginObject();
  writer.key("live");
  writer.writeBool(true);
  writer.key("replay");
  writer.writeBool(false);
  writer.key("tickHz");
  writer.writeInt(tickHz);
  writer.key("heartbeatMs");
  writer.writeInt(heartbeatMs);
  writer.key("maxSessions");
  writer.writeInt(maxSessions);
  writer.endObject();

  writer.key("channels");
  writer.beginArray();
  for (uint32_t i = 0U; i < state::channel::kCount; ++i) {
    const state::ChannelInfo& info = state::channelInfo(i);
    writer.beginObject();
    writer.key("i");
    writer.writeInt(static_cast<int64_t>(i));
    writer.key("id");
    writer.writeString(info.id);
    writer.key("label");
    writer.writeString(info.label);
    writer.key("unit");
    writer.writeString(info.unit);
    writer.key("precision");
    writer.writeInt(2);
    writer.endObject();
  }
  writer.endArray();

  writer.key("topics");
  writer.beginArray();
  for (const ApiTopicInfo& topic : topics) {
    writer.beginObject();
    writer.key("id");
    writer.writeString(topic.id);
    writer.key("topic");
    writer.writeString(topic.topic);
    writer.key("type");
    writer.writeString(topic.type);
    writer.key("staleAfterS");
    writer.writeNumber(topic.staleAfterS, 2U);
    writer.key("lateJoin");
    writer.writeBool(topic.lateJoin);
    writer.key("configured");
    writer.writeBool(topic.configured);
    writer.key("supported");
    writer.writeBool(topic.supported);
    writer.endObject();
  }
  writer.endArray();

  writer.key("specializations");
  writer.beginObject();
  writer.key("registered");
  writer.beginArray();
  for (const std::string& topic : registered) {
    writer.writeString(topic);
  }
  writer.endArray();
  writer.key("seen");
  writer.beginArray();
  for (const std::string& topic : seen) {
    writer.writeString(topic);
  }
  writer.endArray();
  writer.endObject();

  writer.endObject();
  return out;
}

}  // namespace aegis::api
