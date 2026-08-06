#include "aegis/umaa/SpecializationIndex.hpp"

#include <utility>
#include <vector>

namespace aegis::umaa {

void SpecializationIndex::upsert(const std::string& referenceId, DecodedSpecialization spec) {
  byReferenceId_[referenceId] = std::move(spec);
  ++version_;
}

void SpecializationIndex::remove(const std::string& referenceId) {
  if (byReferenceId_.erase(referenceId) > 0U) {
    ++version_;
  }
}

const DecodedSpecialization* SpecializationIndex::find(const std::string& referenceId) const {
  const auto it = byReferenceId_.find(referenceId);
  return (it == byReferenceId_.end()) ? nullptr : &it->second;
}

uint64_t SpecializationIndex::version() const { return version_; }

std::size_t SpecializationIndex::size() const { return byReferenceId_.size(); }

void SpecializationIndex::collectGarbage(uint64_t nowMonotonicNs, uint64_t staleAfterNs,
                                         const std::set<std::string>& referencedIds) {
  std::vector<std::string> expired;
  for (const auto& entry : byReferenceId_) {
    if (referencedIds.count(entry.first) > 0U) {
      continue;
    }
    const uint64_t age = (nowMonotonicNs > entry.second.receptionMonotonicNs)
                             ? (nowMonotonicNs - entry.second.receptionMonotonicNs)
                             : 0U;
    if (age > staleAfterNs) {
      expired.push_back(entry.first);
    }
  }
  for (const std::string& id : expired) {
    byReferenceId_.erase(id);
  }
  if (!expired.empty()) {
    ++version_;
  }
}

}  // namespace aegis::umaa
