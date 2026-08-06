#include "aegis/health/HealthRegistry.hpp"

#include <set>
#include <utility>

#include "aegis/health/FreshnessPolicy.hpp"

namespace aegis::health {

void HealthRegistry::add(std::shared_ptr<TopicHealthRecorder> recorder) {
  std::scoped_lock lock(mutex_);
  recorders_.push_back(std::move(recorder));
}

std::vector<TopicHealthRecord> HealthRegistry::snapshotAll(uint64_t nowMonotonicNs, const DiscoveryInventory* inventory,
                                                           bool reportUnconfigured) const {
  std::scoped_lock lock(mutex_);
  std::vector<TopicHealthRecord> records;
  records.reserve(recorders_.size());
  std::set<std::string> coveredTopics;
  for (const std::shared_ptr<TopicHealthRecorder>& recorder : recorders_) {
    const int32_t discovered = (inventory != nullptr) ? inventory->writerCountFor(recorder->topicName()) : 0;
    TopicHealthRecord record = recorder->snapshot(nowMonotonicNs, discovered);
    if (inventory != nullptr) {
      record.writers = inventory->writersFor(record.topicName);
    }
    coveredTopics.insert(record.topicName);
    records.push_back(std::move(record));
  }

  if ((inventory != nullptr) && reportUnconfigured) {
    for (const std::string& topicName : inventory->topicNames()) {
      if (coveredTopics.count(topicName) > 0U) {
        continue;
      }
      const std::vector<WriterIdentity> writers = inventory->writersFor(topicName);
      TopicHealthRecord record;
      record.channelId = topicName;
      record.topicName = topicName;
      record.typeName = writers.empty() ? "" : writers.front().typeName;
      record.configured = false;
      record.discoveredWriterCount = static_cast<int32_t>(writers.size());
      record.writers = writers;
      record.liveness = evaluateLiveness(record, nowMonotonicNs, record.discoveredWriterCount);
      records.push_back(std::move(record));
    }
  }
  return records;
}

}  // namespace aegis::health
