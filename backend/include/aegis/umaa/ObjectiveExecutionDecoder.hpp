#ifndef AEGIS_UMAA_OBJECTIVEEXECUTIONDECODER_HPP_
#define AEGIS_UMAA_OBJECTIVEEXECUTIONDECODER_HPP_

#include "UMAA/MM/ObjectiveExecutionStatus/ObjectiveExecutionReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/umaa/ObjectiveTracker.hpp"

namespace aegis::umaa {

//! \brief ObjectiveExecutionReportType -> RawObjective in the tracker.
//!
//! Unlike the simple decoders this one targets the tracker, not the state
//! sink: objectives need the pool/specialization join before they become
//! plain state, and that happens at composition time.
class ObjectiveExecutionDecoder {
 public:
  void operator()(const ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType& sample,
                  const core::SampleMeta& meta, ObjectiveTracker* tracker) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_OBJECTIVEEXECUTIONDECODER_HPP_
