#ifndef AEGIS_HEALTH_HEALTHREGISTRY_HPP_
#define AEGIS_HEALTH_HEALTHREGISTRY_HPP_

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "aegis/health/DiscoveryInventory.hpp"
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

  //! \brief One row per recorder, plus -- when an inventory is supplied and
  //! reportUnconfigured is set -- one configured:false row per discovered
  //! topic no recorder covers. A debugging console must show what is on the
  //! bus, not only what it was told to expect.
  std::vector<TopicHealthRecord> snapshotAll(uint64_t nowMonotonicNs, const DiscoveryInventory* inventory = nullptr,
                                             bool reportUnconfigured = false) const;

 private:
  mutable std::mutex mutex_;
  std::vector<std::shared_ptr<TopicHealthRecorder>> recorders_;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_HEALTHREGISTRY_HPP_
