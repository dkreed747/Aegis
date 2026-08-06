#include "aegis/state/BodyFrame.hpp"

#include <cmath>

static const aegis::core::flt64_t kDegreesToRadians = 0.017453292519943295;

namespace aegis::state {

BodyFrameVelocity toBodyFrame(core::flt64_t rollDeg, core::flt64_t pitchDeg, core::flt64_t yawDeg,
                              core::flt64_t northMps, core::flt64_t eastMps, core::flt64_t downMps) {
  const core::flt64_t phi = rollDeg * kDegreesToRadians;
  const core::flt64_t theta = pitchDeg * kDegreesToRadians;
  const core::flt64_t psi = yawDeg * kDegreesToRadians;

  const core::flt64_t cphi = std::cos(phi);
  const core::flt64_t sphi = std::sin(phi);
  const core::flt64_t ctheta = std::cos(theta);
  const core::flt64_t stheta = std::sin(theta);
  const core::flt64_t cpsi = std::cos(psi);
  const core::flt64_t spsi = std::sin(psi);

  BodyFrameVelocity body;
  body.surgeMps = (cpsi * ctheta * northMps) + (spsi * ctheta * eastMps) - (stheta * downMps);
  body.swayMps = (((cpsi * stheta * sphi) - (spsi * cphi)) * northMps) +
                 (((spsi * stheta * sphi) + (cpsi * cphi)) * eastMps) + (ctheta * sphi * downMps);
  body.heaveMps = (((cpsi * stheta * cphi) + (spsi * sphi)) * northMps) +
                  (((spsi * stheta * cphi) - (cpsi * sphi)) * eastMps) + (ctheta * cphi * downMps);
  return body;
}

}  // namespace aegis::state
