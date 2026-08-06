#ifndef AEGIS_HEALTH_HEALTHREGISTRY_HPP_
#define AEGIS_HEALTH_HEALTHREGISTRY_HPP_

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "aegis/health/TopicHealthRecord.hpp"
#include "aegis/health/TopicHealthRecorder.hpp"

namespace aegis::health {

//! \brief Owns the set of per-topic recorders and snapshots them as one table.
//!
//! Mutex-guarded because the specialization registry adds recorders at
//! runtime (from the dispatch thread) while HTTP threads may be mid-snapshot
//! through the state store's health provider.
class HealthRegistry {
 public:
  void add(std::shared_ptr<TopicHealthRecorder> recorder);

  //! \brief One row per recorder. Discovery counts arrive in M4; until then
  //! every row reports zero discovered writers.
  std::vector<TopicHealthRecord> snapshotAll(uint64_t nowMonotonicNs) const;

 private:
  mutable std::mutex mutex_;
  std::vector<std::shared_ptr<TopicHealthRecorder>> recorders_;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_HEALTHREGISTRY_HPP_
