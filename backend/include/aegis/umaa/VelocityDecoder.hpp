#ifndef AEGIS_UMAA_VELOCITYDECODER_HPP_
#define AEGIS_UMAA_VELOCITYDECODER_HPP_

#include "UMAA/SA/VelocityStatus/VelocityReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief VelocityReportType -> state::VelocitySample.
//!
//! velocity() is geographic North/East/Down (despite "Platform" in the UMAA
//! type name) and passes through unchanged; attitude rates are rad/s on the
//! wire and become deg/s here, like every other angle.
class VelocityDecoder {
 public:
  void operator()(const ::UMAA::SA::VelocityStatus::VelocityReportType& sample, const core::SampleMeta& meta,
                  state::IStateSink* sink) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_VELOCITYDECODER_HPP_
