#include "aegis/umaa/TaskStateTable.hpp"

using TaskState = UMAA::Common::MaritimeEnumeration::TaskStateEnumModule::TaskStateEnumType;

namespace aegis::umaa {

std::string taskStateWord(TaskState state) {
  switch (state) {
    case TaskState::AWAITING_EXECUTION_APPROVAL:
      return "AWAITING_EXECUTION_APPROVAL";
    case TaskState::CANCELED:
      return "CANCELED";
    case TaskState::CANCELING:
      return "CANCELING";
    case TaskState::COMPLETED:
      return "COMPLETED";
    case TaskState::EXECUTING:
      return "EXECUTING";
    case TaskState::EXECUTION_APPROVED:
      return "EXECUTION_APPROVED";
    case TaskState::FAILED:
      return "FAILED";
    case TaskState::NOT_PLANNED:
      return "NOT_PLANNED";
    case TaskState::NOT_QUEUED:
      return "NOT_QUEUED";
    case TaskState::PAUSED:
      return "PAUSED";
    case TaskState::PAUSING:
      return "PAUSING";
    case TaskState::PLANNED:
      return "PLANNED";
    case TaskState::PLANNING:
      return "PLANNING";
    case TaskState::QUEUED:
      return "QUEUED";
    case TaskState::QUEUING:
      return "QUEUING";
    case TaskState::RESTARTING:
      return "RESTARTING";
    case TaskState::RESUMING:
      return "RESUMING";
  }
  return "UNKNOWN";
}

}  // namespace aegis::umaa
