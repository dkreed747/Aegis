#ifndef AEGIS_UMAA_OBJECTIVETRACKER_HPP_
#define AEGIS_UMAA_OBJECTIVETRACKER_HPP_

#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "aegis/core/Guid.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::umaa {

//! \brief One tracked objective execution, keyed by the FULL UMAA tuple.
//! objectiveID alone aliases across missions and tasks.
struct RawObjective {
  core::Guid missionId;
  core::Guid objectiveId;
  core::Guid taskId;
  state::VehicleId vehicle;
  std::string stateWord;
  std::string feedback;
  std::optional<int64_t> startEpochNs;
  std::optional<int64_t> endEpochNs;
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;
};

//! \brief Live objective executions. Terminal states (COMPLETED, CANCELED,
//! FAILED) are retained for a grace period so the console shows the
//! completion, then evicted at tick time -- memory stays bounded without a
//! mission planner's cooperation. Dispatch-thread-only; no locks.
class ObjectiveTracker {
 public:
  void upsert(RawObjective objective);

  //! \brief Dispose routing: the 4-part key fields survive key-only samples.
  void removeByKey(const core::Guid& missionId, const core::Guid& objectiveId, const core::Guid& taskId);

  void evictTerminal(uint64_t nowMonotonicNs, uint64_t retainNs);

  const std::map<std::string, RawObjective>& all() const;
  uint64_t version() const;

 private:
  std::map<std::string, RawObjective> byKey_;
  uint64_t version_ = 0U;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_OBJECTIVETRACKER_HPP_
