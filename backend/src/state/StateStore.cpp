#include "aegis/state/StateStore.hpp"

#include <chrono>
#include <utility>

static int64_t wallClockEpochNanos() {
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  return static_cast<int64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          now.time_since_epoch())
          .count());
}

namespace aegis::state {

StateStore::StateStore(std::shared_ptr<core::IMonotonicClock> clock)
    : clock_(std::move(clock)) {
  current_ = std::make_shared<MonitorSnapshot>();
}

void StateStore::applyPose(const VehicleId& vehicle, const PoseSample& pose) {
  VehicleRecord& record = vehicles_[vehicle];
  if (record.displayName.empty()) {
    record.displayName = "UUV-" + vehicle.id().toShortString();
  }
  record.pose = pose;
  record.dirty = true;
  dirty_ = true;
}

void StateStore::setDisplayName(const VehicleId& vehicle,
                                const std::string& name) {
  VehicleRecord& record = vehicles_[vehicle];
  record.displayName = name;
  record.dirty = true;
  dirty_ = true;
}

void StateStore::setHealthProvider(HealthProvider provider) {
  healthProvider_ = std::move(provider);
}

void StateStore::flush(uint64_t nowMonotonicNs) {
  std::shared_ptr<const std::vector<health::TopicHealthRecord>> health;
  if (healthProvider_) {
    health = std::make_shared<const std::vector<health::TopicHealthRecord>>(
        healthProvider_());
  }

  // Always rebuild on tick. Structural sharing makes it cheap, and it is what
  // lets ages advance for vehicles that have gone quiet.
  std::shared_ptr<MonitorSnapshot> next = std::make_shared<MonitorSnapshot>();
  ++sequence_;
  next->sequence = sequence_;
  next->generatedEpochNs = wallClockEpochNanos();
  next->monotonicNs = nowMonotonicNs;
  next->health = health;

  for (auto it = vehicles_.begin(); it != vehicles_.end(); ++it) {
    VehicleRecord& record = it->second;
    if (record.dirty || !record.published) {
      std::shared_ptr<VehicleView> view = std::make_shared<VehicleView>();
      view->vehicle = it->first;
      view->displayName = record.displayName;
      view->pose = record.pose;
      record.published = view;
      record.dirty = false;
    }
    next->vehicles.push_back(it->first);
    // Unchanged views are shared by pointer, so a snapshot where only one
    // vehicle moved costs one small copy rather than a deep clone.
    next->vehicleViews[it->first] = record.published;
  }

  dirty_ = false;

  {
    std::scoped_lock lock(snapshotMutex_);
    current_ = next;
  }
}

std::shared_ptr<const MonitorSnapshot> StateStore::snapshot() const {
  std::scoped_lock lock(snapshotMutex_);
  return current_;
}

}  // namespace aegis::state
