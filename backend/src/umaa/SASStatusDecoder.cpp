#include "aegis/umaa/SASStatusDecoder.hpp"

#include <string>

#include "aegis/umaa/UmaaIdentity.hpp"

using ActivationState = UMAA::Common::MaritimeEnumeration::ActivationStateEnumModule::ActivationStateEnumType;

static std::string activationStateWord(ActivationState state) {
  switch (state) {
    case ActivationState::ACTIVE:
      return "ACTIVE";
    case ActivationState::ERROR:
      return "ERROR";
    case ActivationState::OFF:
      return "OFF";
    case ActivationState::READY:
      return "READY";
    case ActivationState::STANDBY:
      return "STANDBY";
  }
  // A newer robot may know states this build does not; never crash on one.
  return "UNKNOWN";
}

namespace aegis::umaa {

void SASStatusDecoder::operator()(const ::UMAA::SEM::SASStatus::SASStatusReportType& sample,
                                  const core::SampleMeta& meta, state::IStateSink* sink) const {
  if ((sink == nullptr) || !meta.validData) {
    return;
  }

  state::SasStatusSample status;
  status.receptionMonotonicNs = meta.receptionMonotonicNs;
  status.sourceEpochNs = toEpochNanos(sample.timeStamp());
  status.state = activationStateWord(sample.currentState());

  sink->applySasStatus(vehicleFromServiceSource(sample.source()), toGuid(sample.source().id()), status);
}

}  // namespace aegis::umaa
