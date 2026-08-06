#ifndef AEGIS_STATE_SPEEDSAMPLE_HPP_
#define AEGIS_STATE_SPEEDSAMPLE_HPP_

#include <cstdint>
#include <optional>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief SpeedReportType in Aegis terms. Every data field of the UMAA type is
//! @optional -- a report can legitimately carry nothing but a timestamp -- so
//! both speeds stay optional here and absent renders as an em dash.
struct SpeedSample {
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;

  std::optional<core::flt64_t> sogMps;
  std::optional<core::flt64_t> stwMps;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_SPEEDSAMPLE_HPP_
