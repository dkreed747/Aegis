#ifndef AEGIS_STATE_OBJECTIVESTATE_HPP_
#define AEGIS_STATE_OBJECTIVESTATE_HPP_

#include <cstdint>
#include <optional>
#include <string>

#include "aegis/core/Guid.hpp"

namespace aegis::state {

//! \brief One tracked objective execution. UMAA keys these by the full
//! (source, missionID, objectiveID, taskID) tuple; the name and
//! specialization link are joined from the objective pool when present, and
//! absent when no mission-plan publisher is on the bus (graceful degradation,
//! never invention).
struct ObjectiveState {
  core::Guid missionId;
  core::Guid objectiveId;
  core::Guid taskId;

  //! TaskStateEnum word (EXECUTING, PAUSED, ...) or UNKNOWN.
  std::string state;
  std::string feedback;

  //! UMAA's only ETA mechanism: estimated when in the future, actual when in
  //! the past. There is no progress percentage on the wire.
  std::optional<int64_t> startEpochNs;
  std::optional<int64_t> endEpochNs;

  std::optional<std::string> name;
  std::optional<std::string> specializationTopic;
  //! RenderableFeature.id of the decoded specialization, when one exists.
  std::optional<std::string> featureId;

  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_OBJECTIVESTATE_HPP_
