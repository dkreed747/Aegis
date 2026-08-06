#ifndef AEGIS_UMAA_SASSTATUSDECODER_HPP_
#define AEGIS_UMAA_SASSTATUSDECODER_HPP_

#include "UMAA/SEM/SASStatus/SASStatusReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief SASStatusReportType -> state::SasStatusSample.
//!
//! A SEM service topic: source.id is the payload service, source.parentID the
//! vehicle. Both matter -- the vehicle keys the record, the service guid keys
//! the payload merge with SASConfig.
class SASStatusDecoder {
 public:
  void operator()(const ::UMAA::SEM::SASStatus::SASStatusReportType& sample, const core::SampleMeta& meta,
                  state::IStateSink* sink) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SASSTATUSDECODER_HPP_
