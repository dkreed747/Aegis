#ifndef AEGIS_UMAA_GLOBALPOSEDECODER_HPP_
#define AEGIS_UMAA_GLOBALPOSEDECODER_HPP_

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief GlobalPoseReportType -> state::PoseSample.
//!
//! A value-type functor, not a class hierarchy: decoders are stateless, so
//! they are trivially testable by handing one a hand-built UMAA sample and
//! asserting on a MockStateSink. No DDS involved.
class GlobalPoseDecoder {
 public:
  void operator()(const ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType& sample, const core::SampleMeta& meta,
                  state::IStateSink* sink) const;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_GLOBALPOSEDECODER_HPP_
