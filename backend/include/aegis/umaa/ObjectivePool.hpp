#ifndef AEGIS_UMAA_OBJECTIVEPOOL_HPP_
#define AEGIS_UMAA_OBJECTIVEPOOL_HPP_

#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "UMAA/MM/BaseType/TaskPlanType.hpp"
#include "aegis/core/SampleMeta.hpp"

namespace aegis::umaa {

class SpecializationRegistry;

//! \brief What an ObjectiveType tells the console about an objective: its
//! display name and the specialization triple that keys the render join.
struct ObjectiveMeta {
  std::string name;
  std::string specializationId;
  int64_t specializationEpochNs = 0;
  std::string specializationTopic;
};

//! \brief A PASSIVE pool of ObjectiveType instances from the
//! TaskPlanTypeObjectivesSetElement topic, keyed by objectiveID.
//!
//! Deliberately not an assembled LargeSet: Aegis only ever joins FROM an
//! authoritative ObjectiveExecutionReport, so set validity is irrelevant --
//! "latest ObjectiveType per objectiveID" is the whole requirement, and full
//! assembly would drag in the mission/task plan trees for zero display value.
//!
//! Every upsert asks the registry to subscribe to the objective's
//! specializationTopic -- which is what spins up e.g. the RouteObjective
//! readers BEFORE execution even starts. Dispatch-thread-only; no locks.
class ObjectivePool {
 public:
  explicit ObjectivePool(SpecializationRegistry* registry);

  void onSample(const ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement& element, const core::SampleMeta& meta);

  const ObjectiveMeta* find(const std::string& objectiveId) const;
  uint64_t version() const;
  std::size_t size() const;

 private:
  SpecializationRegistry* registry_;
  std::map<std::string, ObjectiveMeta> byObjectiveId_;
  //! (setID,elementID) -> objectiveID: disposes are key-only, and the DDS key
  //! is NOT the objectiveID, so removal needs the reverse map.
  std::map<std::string, std::string> elementKeyToObjectiveId_;
  uint64_t version_ = 0U;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_OBJECTIVEPOOL_HPP_
