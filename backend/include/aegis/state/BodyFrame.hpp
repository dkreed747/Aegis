#ifndef AEGIS_STATE_BODYFRAME_HPP_
#define AEGIS_STATE_BODYFRAME_HPP_

#include "aegis/core/Types.hpp"

namespace aegis::state {

struct BodyFrameVelocity {
  core::flt64_t surgeMps = 0.0;
  core::flt64_t swayMps = 0.0;
  core::flt64_t heaveMps = 0.0;
};

//! \brief Rotates a geographic NED velocity into the body frame.
//!
//! v_body = R^T v_ned with R = Rz(yaw) Ry(pitch) Rx(roll), the standard
//! aerospace 3-2-1 sequence. Surge is +forward, sway +starboard, heave
//! +down. Stateless: the caller owns the pairing policy (which attitude to
//! use and how stale it may be).
BodyFrameVelocity toBodyFrame(core::flt64_t rollDeg, core::flt64_t pitchDeg, core::flt64_t yawDeg,
                              core::flt64_t northMps, core::flt64_t eastMps, core::flt64_t downMps);

}  // namespace aegis::state

#endif  // AEGIS_STATE_BODYFRAME_HPP_
