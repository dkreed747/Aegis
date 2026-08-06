#ifndef AEGIS_STATE_POSESAMPLE_HPP_
#define AEGIS_STATE_POSESAMPLE_HPP_

#include <cstdint>
#include <optional>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief Vehicle pose in Aegis terms. No UMAA type, no DDS type.
//!
//! Optionals are faithful to the IDL: depth, altitudeASF and altitudeAGL are
//! all @optional in GlobalPoseReportType, and the UI needs to render an em dash
//! rather than a plausible zero when they are absent.
struct PoseSample {
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;

  core::flt64_t latitudeDeg = 0.0;
  core::flt64_t longitudeDeg = 0.0;

  //! Attitude yaw, which is what the design's "Heading °T" readout shows.
  core::flt64_t yawDeg = 0.0;
  core::flt64_t rollDeg = 0.0;
  core::flt64_t pitchDeg = 0.0;

  //! GlobalPoseReportType carries course separately from attitude yaw. They
  //! differ by the crab angle, so both are kept rather than conflated.
  core::flt64_t courseDeg = 0.0;

  std::optional<core::flt64_t> depthMeters;
  //! Above sea FLOOR. altitudeAGL is the wrong field for a UUV.
  std::optional<core::flt64_t> altitudeAboveFloorMeters;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_POSESAMPLE_HPP_
