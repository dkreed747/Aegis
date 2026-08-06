#ifndef AEGIS_UMAA_SPEEDDECODER_HPP_
#define AEGIS_UMAA_SPEEDDECODER_HPP_

#include "UMAA/SA/SpeedStatus/SpeedReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief SpeedReportType -> state::SpeedSample. Every data field of the
//! source type is @optional and is preserved as such.
class SpeedDecoder {
 public:
  void operator()(const ::UMAA::SA::SpeedStatus::SpeedReportType& sample, const core::SampleMeta& meta,
                  state::IStateSink* sink) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SPEEDDECODER_HPP_
