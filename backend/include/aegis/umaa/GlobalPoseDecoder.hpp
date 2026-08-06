#ifndef AEGIS_UMAA_GLOBALPOSEDECODER_HPP_
#define AEGIS_UMAA_GLOBALPOSEDECODER_HPP_

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/state/IStateSink.hpp"

namespace aegis::umaa {

//! \brief Converts UMAA epoch time to epoch nanoseconds.
//!
//! UMAA DateTime is {int64 seconds, int32 nanoseconds}. umaa-cpp provides
//! chrono -> DateTime but no converter the other way, so Aegis adds one.
int64_t toEpochNanos(const ::UMAA::Common::Measurement::DateTime& timestamp);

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
