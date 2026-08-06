#ifndef AEGIS_UMAA_SASCONFIGDECODER_HPP_
#define AEGIS_UMAA_SASCONFIGDECODER_HPP_

#include "UMAA/SEM/SASConfig/SASConfigReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief SASConfigReportType -> state::SasConfigSample. The UMAA type has no
//! frequency or mode fields; configuration is the named profile URI.
class SASConfigDecoder {
 public:
  void operator()(const ::UMAA::SEM::SASConfig::SASConfigReportType& sample, const core::SampleMeta& meta,
                  state::IStateSink* sink) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SASCONFIGDECODER_HPP_
