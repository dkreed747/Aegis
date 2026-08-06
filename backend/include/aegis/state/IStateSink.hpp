#ifndef AEGIS_STATE_ISTATESINK_HPP_
#define AEGIS_STATE_ISTATESINK_HPP_

#include "aegis/state/PoseSample.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::state {

//! \brief Where every decoder writes, and the highest-value seam in the design.
//!
//! Every argument is a plain Aegis type -- no UMAA, no DDS. Two consequences:
//!   - Each decoder is unit-tested by handing it a hand-built UMAA sample and
//!     asserting on a GMock of this interface, with no participant and no
//!     network. That is where the field-mapping bugs die: depth vs altitudeASF
//!     vs altitudeAGL, radians vs degrees, absent optionals, union
//!     discriminators.
//!   - The replay source feeds the same sink as the live listener path, so the
//!     state model, health table and API layer need no notion of which is
//!     running.
class IStateSink {
 public:
  virtual ~IStateSink() = default;

  virtual void applyPose(const VehicleId& vehicle, const PoseSample& pose) = 0;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_ISTATESINK_HPP_
