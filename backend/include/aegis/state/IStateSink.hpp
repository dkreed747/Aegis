#ifndef AEGIS_STATE_ISTATESINK_HPP_
#define AEGIS_STATE_ISTATESINK_HPP_

#include <vector>

#include "aegis/core/Guid.hpp"
#include "aegis/state/ObjectiveState.hpp"
#include "aegis/state/PoseSample.hpp"
#include "aegis/state/RenderableFeature.hpp"
#include "aegis/state/SasConfigSample.hpp"
#include "aegis/state/SasStatusSample.hpp"
#include "aegis/state/SpeedSample.hpp"
#include "aegis/state/VehicleId.hpp"
#include "aegis/state/VelocitySample.hpp"

namespace aegis::state {

//! \brief Where every decoder writes, and the highest-value seam in the design.
//!
//! Every argument is a plain Aegis type -- no UMAA, no DDS. Two consequences:
//!   - Each decoder is unit-tested by handing it a hand-built UMAA sample and
//!     asserting on a GMock of this interface, with no participant and no
//!     network. That is where the field-mapping bugs die: depth vs altitudeASF
//!     vs altitudeAGL, radians vs degrees, absent optionals, union
//!     discriminators.
//!   - A future replay source feeds the same sink as the live listener path,
//!     so the state model, health table and API layer need no notion of which
//!     is running.
//!
//! One interface with sibling methods rather than a split per topic family:
//! the seam exists for replay, which must feed the union anyway, so a split
//! would buy no isolation -- only double wiring and a second mock.
class IStateSink {
 public:
  virtual ~IStateSink() = default;

  virtual void applyPose(const VehicleId& vehicle, const PoseSample& pose) = 0;
  virtual void applySpeed(const VehicleId& vehicle, const SpeedSample& speed) = 0;
  virtual void applyVelocity(const VehicleId& vehicle, const VelocitySample& velocity) = 0;

  //! Payload streams carry the SERVICE guid alongside the vehicle: status and
  //! config reports for the same payload merge on it.
  virtual void applySasStatus(const VehicleId& vehicle, const core::Guid& payloadId, const SasStatusSample& status) = 0;
  virtual void applySasConfig(const VehicleId& vehicle, const core::Guid& payloadId, const SasConfigSample& config) = 0;

  //! Composed wholesale by the mission-side composer, and called ONLY when
  //! content actually changed -- the store bumps its stateSeq on every call.
  virtual void applyFeatures(const VehicleId& vehicle, std::vector<RenderableFeature> features) = 0;
  virtual void applyObjectives(const VehicleId& vehicle, std::vector<ObjectiveState> objectives) = 0;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_ISTATESINK_HPP_
