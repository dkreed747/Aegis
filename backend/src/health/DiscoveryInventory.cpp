#include "aegis/health/DiscoveryInventory.hpp"

#include <set>

namespace aegis::health {

void DiscoveryInventory::upsert(const WriterIdentity& writer) {
  auto it = byGuid_.find(writer.guid);
  if (it == byGuid_.end()) {
    byGuid_[writer.guid] = writer;
    return;
  }
  const uint64_t firstSeen = it->second.firstSeenMonotonicNs;
  it->second = writer;
  it->second.firstSeenMonotonicNs = firstSeen;
}

void DiscoveryInventory::removeByGuid(const std::string& guid) { byGuid_.erase(guid); }

int32_t DiscoveryInventory::writerCountFor(const std::string& topicName) const {
  int32_t count = 0;
  for (const auto& entry : byGuid_) {
    if (entry.second.topicName == topicName) {
      ++count;
    }
  }
  return count;
}

std::vector<WriterIdentity> DiscoveryInventory::writersFor(const std::string& topicName) const {
  std::vector<WriterIdentity> out;
  for (const auto& entry : byGuid_) {
    if (entry.second.topicName == topicName) {
      out.push_back(entry.second);
    }
  }
  return out;
}

std::vector<std::string> DiscoveryInventory::topicNames() const {
  std::set<std::string> names;
  for (const auto& entry : byGuid_) {
    names.insert(entry.second.topicName);
  }
  return std::vector<std::string>(names.begin(), names.end());
}

std::size_t DiscoveryInventory::size() const { return byGuid_.size(); }

}  // namespace aegis::health
