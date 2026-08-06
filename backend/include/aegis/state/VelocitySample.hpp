#ifndef AEGIS_STATE_VELOCITYSAMPLE_HPP_
#define AEGIS_STATE_VELOCITYSAMPLE_HPP_

#include <cstdint>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief VelocityReportType in Aegis terms.
//!
//! The UMAA type's velocity is geographic North/East/Down despite "Platform"
//! in its name -- UMAA 6.0 has no body-frame velocity. Surge/sway/heave are
//! DERIVED downstream by rotating this vector through the vehicle attitude.
struct VelocitySample {
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;

  core::flt64_t northMps = 0.0;
  core::flt64_t eastMps = 0.0;
  core::flt64_t downMps = 0.0;

  core::flt64_t rollRateDps = 0.0;
  core::flt64_t pitchRateDps = 0.0;
  core::flt64_t yawRateDps = 0.0;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_VELOCITYSAMPLE_HPP_
