#include "aegis/health/HealthRegistry.hpp"

#include <utility>

namespace aegis::health {

void HealthRegistry::add(std::shared_ptr<TopicHealthRecorder> recorder) {
  std::scoped_lock lock(mutex_);
  recorders_.push_back(std::move(recorder));
}

std::vector<TopicHealthRecord> HealthRegistry::snapshotAll(uint64_t nowMonotonicNs) const {
  std::scoped_lock lock(mutex_);
  std::vector<TopicHealthRecord> records;
  records.reserve(recorders_.size());
  for (const std::shared_ptr<TopicHealthRecorder>& recorder : recorders_) {
    records.push_back(recorder->snapshot(nowMonotonicNs, 0));
  }
  return records;
}

}  // namespace aegis::health
