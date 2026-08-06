#include "aegis/state/StateStore.hpp"

#include <cstdlib>
#include <utility>

#include "aegis/core/WallClock.hpp"
#include "aegis/state/BodyFrame.hpp"

static const int64_t kNanosPerMilli = 1000000LL;

namespace aegis::state {

StateStore::StateStore(std::shared_ptr<core::IMonotonicClock> clock, StateStoreConfig config)
    : clock_(std::move(clock)), config_(config), channelStore_(std::make_shared<ChannelStore>(config.channelCapacity)) {
  current_ = std::make_shared<MonitorSnapshot>();
}

StateStore::VehicleRecord& StateStore::recordFor(const VehicleId& vehicle) {
  VehicleRecord& record = vehicles_[vehicle];
  if (record.displayName.empty()) {
    record.displayName = "UUV-" + vehicle.id().toShortString();
  }
  return record;
}

void StateStore::appendChannel(VehicleRecord& record, const VehicleId& vehicle, uint32_t channelIndex,
                               uint64_t receptionNs, core::flt64_t value) {
  const int64_t tMs = core::wallClockEpochNanos() / kNanosPerMilli;
  channelStore_->append(vehicle, channelIndex, tMs, static_cast<core::flt32_t>(value));
  record.latestChannels[channelIndex] = ChannelValue{static_cast<core::flt32_t>(value), receptionNs};
}

void StateStore::applyPose(const VehicleId& vehicle, const PoseSample& pose) {
  VehicleRecord& record = recordFor(vehicle);
  record.pose = pose;
  record.kinematicsDirty = true;

  appendChannel(record, vehicle, channel::kRoll, pose.receptionMonotonicNs, pose.rollDeg);
  appendChannel(record, vehicle, channel::kPitch, pose.receptionMonotonicNs, pose.pitchDeg);
  appendChannel(record, vehicle, channel::kYaw, pose.receptionMonotonicNs, pose.yawDeg);
  if (pose.depthMeters.has_value()) {
    appendChannel(record, vehicle, channel::kDepth, pose.receptionMonotonicNs, pose.depthMeters.value());
  }
  if (pose.altitudeAboveFloorMeters.has_value()) {
    appendChannel(record, vehicle, channel::kAltitude, pose.receptionMonotonicNs,
                  pose.altitudeAboveFloorMeters.value());
  }
}

void StateStore::applySpeed(const VehicleId& vehicle, const SpeedSample& speed) {
  VehicleRecord& record = recordFor(vehicle);
  record.kinematicsDirty = true;
  // Absent optionals append nothing: a gap in the sparkline is the truth,
  // a zero would be a lie.
  if (speed.sogMps.has_value()) {
    appendChannel(record, vehicle, channel::kSog, speed.receptionMonotonicNs, speed.sogMps.value());
  }
  if (speed.stwMps.has_value()) {
    appendChannel(record, vehicle, channel::kStw, speed.receptionMonotonicNs, speed.stwMps.value());
  }
}

void StateStore::applyVelocity(const VehicleId& vehicle, const VelocitySample& velocity) {
  VehicleRecord& record = recordFor(vehicle);
  record.kinematicsDirty = true;

  appendChannel(record, vehicle, channel::kRollRate, velocity.receptionMonotonicNs, velocity.rollRateDps);
  appendChannel(record, vehicle, channel::kPitchRate, velocity.receptionMonotonicNs, velocity.pitchRateDps);
  appendChannel(record, vehicle, channel::kYawRate, velocity.receptionMonotonicNs, velocity.yawRateDps);

  bool paired = false;
  if (record.pose.has_value()) {
    const uint64_t poseNs = record.pose.value().receptionMonotonicNs;
    const uint64_t velocityNs = velocity.receptionMonotonicNs;
    const uint64_t skewNs = (poseNs > velocityNs) ? (poseNs - velocityNs) : (velocityNs - poseNs);
    paired = skewNs <= (static_cast<uint64_t>(config_.derivedMaxSkewMs) * static_cast<uint64_t>(kNanosPerMilli));
  }
  if (paired) {
    const PoseSample& pose = record.pose.value();
    const BodyFrameVelocity body =
        toBodyFrame(pose.rollDeg, pose.pitchDeg, pose.yawDeg, velocity.northMps, velocity.eastMps, velocity.downMps);
    appendChannel(record, vehicle, channel::kSurge, velocity.receptionMonotonicNs, body.surgeMps);
    appendChannel(record, vehicle, channel::kSway, velocity.receptionMonotonicNs, body.swayMps);
    appendChannel(record, vehicle, channel::kHeave, velocity.receptionMonotonicNs, body.heaveMps);
  } else {
    // Stale or absent attitude: clear the latest values so the wire carries
    // null rather than a body frame computed against the wrong rotation.
    record.latestChannels[channel::kSurge].reset();
    record.latestChannels[channel::kSway].reset();
    record.latestChannels[channel::kHeave].reset();
  }
}

void StateStore::applySasStatus(const VehicleId& vehicle, const core::Guid& payloadId, const SasStatusSample& status) {
  VehicleRecord& record = recordFor(vehicle);
  PayloadRecord& payload = record.payloads[payloadId.toString()];
  payload.state = status.state;
  payload.lastStatusMonotonicNs = status.receptionMonotonicNs;
  record.stateDirty = true;
}

void StateStore::applySasConfig(const VehicleId& vehicle, const core::Guid& payloadId, const SasConfigSample& config) {
  VehicleRecord& record = recordFor(vehicle);
  PayloadRecord& payload = record.payloads[payloadId.toString()];
  payload.nameUri = config.nameUri;
  payload.autoOffMode = config.autoOffMode;
  record.stateDirty = true;
}

void StateStore::applyFeatures(const VehicleId& vehicle, std::vector<RenderableFeature> features) {
  VehicleRecord& record = recordFor(vehicle);
  record.features = std::make_shared<const std::vector<RenderableFeature>>(std::move(features));
  record.stateDirty = true;
}

void StateStore::applyObjectives(const VehicleId& vehicle, std::vector<ObjectiveState> objectives) {
  VehicleRecord& record = recordFor(vehicle);
  record.objectives = std::make_shared<const std::vector<ObjectiveState>>(std::move(objectives));
  record.stateDirty = true;
}

void StateStore::setDisplayName(const VehicleId& vehicle, const std::string& name) {
  VehicleRecord& record = vehicles_[vehicle];
  record.displayName = name;
  record.kinematicsDirty = true;
}

void StateStore::setHealthProvider(HealthProvider provider) { healthProvider_ = std::move(provider); }

void StateStore::flush(uint64_t nowMonotonicNs) {
  std::shared_ptr<const std::vector<health::TopicHealthRecord>> health;
  if (healthProvider_) {
    health = std::make_shared<const std::vector<health::TopicHealthRecord>>(healthProvider_());
  }

  // Always rebuild on tick. Structural sharing makes it cheap, and it is what
  // lets ages advance for vehicles that have gone quiet.
  std::shared_ptr<MonitorSnapshot> next = std::make_shared<MonitorSnapshot>();
  ++sequence_;
  next->sequence = sequence_;
  next->generatedEpochNs = core::wallClockEpochNanos();
  next->monotonicNs = nowMonotonicNs;
  next->health = health;

  for (auto it = vehicles_.begin(); it != vehicles_.end(); ++it) {
    VehicleRecord& record = it->second;
    if (record.stateDirty) {
      ++record.stateSeq;
    }
    if (record.kinematicsDirty || record.stateDirty || !record.published) {
      std::shared_ptr<VehicleView> view = std::make_shared<VehicleView>();
      view->vehicle = it->first;
      view->displayName = record.displayName;
      view->pose = record.pose;
      view->latestChannels = record.latestChannels;
      view->stateSeq = record.stateSeq;
      view->features = record.features;
      view->objectives = record.objectives;
      std::vector<PayloadState> payloads;
      payloads.reserve(record.payloads.size());
      for (const auto& entry : record.payloads) {
        PayloadState payload;
        payload.id = entry.first;
        payload.nameUri = entry.second.nameUri;
        payload.state = entry.second.state;
        payload.autoOffMode = entry.second.autoOffMode;
        payload.lastStatusMonotonicNs = entry.second.lastStatusMonotonicNs;
        payloads.push_back(std::move(payload));
      }
      view->payloads = std::make_shared<const std::vector<PayloadState>>(std::move(payloads));
      record.published = view;
      record.kinematicsDirty = false;
      record.stateDirty = false;
    }
    next->vehicles.push_back(it->first);
    // Unchanged views are shared by pointer, so a snapshot where only one
    // vehicle moved costs one small copy rather than a deep clone.
    next->vehicleViews[it->first] = record.published;
  }

  {
    std::scoped_lock lock(snapshotMutex_);
    current_ = next;
  }
}

std::shared_ptr<const MonitorSnapshot> StateStore::snapshot() const {
  std::scoped_lock lock(snapshotMutex_);
  return current_;
}

std::shared_ptr<ChannelStore> StateStore::channelStore() const { return channelStore_; }

}  // namespace aegis::state
