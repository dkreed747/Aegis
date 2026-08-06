#include "aegis/umaa/ObjectiveExecutionDecoder.hpp"

#include "aegis/umaa/TaskStateTable.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

void ObjectiveExecutionDecoder::operator()(
    const ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType& sample, const core::SampleMeta& meta,
    ObjectiveTracker* tracker) const {
  if (tracker == nullptr) {
    return;
  }
  const core::Guid missionId = toGuid(sample.missionID());
  const core::Guid objectiveId = toGuid(sample.objectiveID());
  const core::Guid taskId = toGuid(sample.taskID());

  if (!meta.validData) {
    // Dispose: all four key fields survive key-only samples.
    tracker->removeByKey(missionId, objectiveId, taskId);
    return;
  }

  RawObjective objective;
  objective.missionId = missionId;
  objective.objectiveId = objectiveId;
  objective.taskId = taskId;
  objective.vehicle = vehicleFromServiceSource(sample.source());
  objective.stateWord = taskStateWord(sample.state());
  objective.feedback = sample.feedback();
  if (sample.startTime().has_value()) {
    objective.startEpochNs = toEpochNanos(sample.startTime().value());
  }
  if (sample.endTime().has_value()) {
    objective.endEpochNs = toEpochNanos(sample.endTime().value());
  }
  objective.receptionMonotonicNs = meta.receptionMonotonicNs;
  objective.sourceEpochNs = toEpochNanos(sample.timeStamp());

  tracker->upsert(std::move(objective));
}

}  // namespace aegis::umaa
