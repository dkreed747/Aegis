#ifndef AEGIS_TOOLS_CLIENTS_VEHICLESIMULATOR_HPP_
#define AEGIS_TOOLS_CLIENTS_VEHICLESIMULATOR_HPP_

#include <array>
#include <cstdint>

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "UMAA/SA/SpeedStatus/SpeedReportType.hpp"
#include "UMAA/SA/VelocityStatus/VelocityReportType.hpp"
#include "UMAA/SEM/SASConfig/SASConfigReportType.hpp"
#include "UMAA/SEM/SASStatus/SASStatusReportType.hpp"
#include "aegis/core/Types.hpp"

namespace aegis::tools {

//! \brief A synthetic UMAA vehicle for exercising the console with no robot.
//!
//! Hand-rolled kinematics rather than a mock, per the CLAUDE.md carve-out: a
//! mock cannot express continuous vehicle motion, and the point of this tool is
//! to produce a plausibly moving target for the map, the 3D view and the
//! sparklines.
//!
//! Motion is a slow circle at gently varying depth with pitch and roll
//! oscillations. Speed and velocity reports are exact derivatives of the same
//! model, so the console's derived body-frame channels have a visual truth:
//! surge tracks SOG and sway stays near zero.
class VehicleSimulator {
 public:
  VehicleSimulator(const std::array<uint8_t, 16>& sourceId, core::flt64_t originLatitudeDeg,
                   core::flt64_t originLongitudeDeg);

  //! \brief Advances the model by \p deltaSeconds and returns the next report.
  ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType step(core::flt64_t deltaSeconds);

  //! \brief Reports for the CURRENT model state; call after step().
  ::UMAA::SA::SpeedStatus::SpeedReportType speedReport() const;
  ::UMAA::SA::VelocityStatus::VelocityReportType velocityReport() const;

  //! \brief SAS payload reports. The service source id is distinct from the
  //! vehicle id, with parentID = vehicle -- the association rule the daemon
  //! decodes by.
  ::UMAA::SEM::SASStatus::SASStatusReportType sasStatusReport() const;
  ::UMAA::SEM::SASConfig::SASConfigReportType sasConfigReport() const;

 private:
  core::flt64_t currentPhase() const;

  std::array<uint8_t, 16> sourceId_;
  std::array<uint8_t, 16> sasServiceId_;
  core::flt64_t originLatitudeDeg_;
  core::flt64_t originLongitudeDeg_;
  core::flt64_t elapsedSeconds_ = 0.0;
};

}  // namespace aegis::tools

#endif  // AEGIS_TOOLS_CLIENTS_VEHICLESIMULATOR_HPP_
