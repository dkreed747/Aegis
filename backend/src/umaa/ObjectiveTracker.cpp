#include "aegis/umaa/ObjectiveTracker.hpp"

#include <utility>
#include <vector>

namespace aegis::umaa {

static std::string keyText(const core::Guid& missionId, const core::Guid& objectiveId, const core::Guid& taskId) {
  return missionId.toString() + "/" + objectiveId.toString() + "/" + taskId.toString();
}

static bool isTerminal(const std::string& stateWord) {
  return (stateWord == "COMPLETED") || (stateWord == "CANCELED") || (stateWord == "FAILED");
}

void ObjectiveTracker::upsert(RawObjective objective) {
  byKey_[keyText(objective.missionId, objective.objectiveId, objective.taskId)] = std::move(objective);
  ++version_;
}

void ObjectiveTracker::removeByKey(const core::Guid& missionId, const core::Guid& objectiveId,
                                   const core::Guid& taskId) {
  if (byKey_.erase(keyText(missionId, objectiveId, taskId)) > 0U) {
    ++version_;
  }
}

void ObjectiveTracker::evictTerminal(uint64_t nowMonotonicNs, uint64_t retainNs) {
  std::vector<std::string> expired;
  for (const auto& entry : byKey_) {
    if (!isTerminal(entry.second.stateWord)) {
      continue;
    }
    const uint64_t age =
        (nowMonotonicNs > entry.second.receptionMonotonicNs) ? (nowMonotonicNs - entry.second.receptionMonotonicNs)
                                                             : 0U;
    if (age > retainNs) {
      expired.push_back(entry.first);
    }
  }
  for (const std::string& key : expired) {
    byKey_.erase(key);
  }
  if (!expired.empty()) {
    ++version_;
  }
}

const std::map<std::string, RawObjective>& ObjectiveTracker::all() const { return byKey_; }

uint64_t ObjectiveTracker::version() const { return version_; }

}  // namespace aegis::umaa
