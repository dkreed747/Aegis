#ifndef AEGIS_TOOLS_CLIENTS_MISSIONSCENARIO_HPP_
#define AEGIS_TOOLS_CLIENTS_MISSIONSCENARIO_HPP_

#include <array>
#include <cstdint>
#include <dds/dds.hpp>

#include "UMAA/MM/BaseType/CircleObjectiveType.hpp"
#include "UMAA/MM/BaseType/RouteObjectiveType.hpp"
#include "UMAA/MM/BaseType/TaskPlanType.hpp"
#include "UMAA/MM/Conditional/WaterZoneConditionalType.hpp"
#include "UMAA/MM/ConditionalReport/ConditionalReportType.hpp"
#include "UMAA/MM/ObjectiveExecutionStatus/ObjectiveExecutionReportType.hpp"
#include "aegis/core/Types.hpp"

namespace aegis::tools {

//! \brief Canned mission data for the synthetic vehicle: a keep-in polygon
//! ("OpArea Alpha") and a keep-out ellipse ("No-Go Bravo"), published as a
//! ConditionalReport large set whose elements name their WaterZone
//! specializations by topic string -- exactly the runtime-discovery path the
//! console's specialization registry exists for.
//!
//! Writers are TRANSIENT_LOCAL and live as long as this object, so a console
//! joining late still receives everything. Elements and metadata are written
//! directly; umaa-cpp's LargeSetWriter is deliberately not used, so this tool
//! never includes Logger.h and cannot publish LogReports.
class MissionScenario {
 public:
  MissionScenario(const ::dds::domain::DomainParticipant& participant, const ::dds::pub::Publisher& publisher,
                  const std::array<uint8_t, 16>& vehicleId, core::flt64_t originLatitudeDeg,
                  core::flt64_t originLongitudeDeg);

  //! \brief Publishes the whole scenario once. Idempotent by keys.
  void publishScenario();

  //! \brief 1 Hz: the EXECUTING objective report, with leg feedback derived
  //! from elapsed time so the card shows life.
  void publishExecutionTick(core::flt64_t elapsedSeconds);

 private:
  std::array<uint8_t, 16> deriveGuid(uint8_t salt) const;
  void publishRoute(const ::UMAA::Common::Measurement::DateTime& stamp);

  std::array<uint8_t, 16> vehicleId_;
  core::flt64_t originLatitudeDeg_;
  core::flt64_t originLongitudeDeg_;
  int64_t startEpochNs_ = 0;

  ::dds::pub::DataWriter<::UMAA::MM::ConditionalReport::ConditionalReportType> reportWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement> elementWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::Conditional::WaterZoneConditionalType> zoneWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement> objectiveElementWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::BaseType::RouteObjectiveType> routeWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::BaseType::CircleObjectiveType> circleWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement> waypointWriter_;
  ::dds::pub::DataWriter<::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType> executionWriter_;
};

}  // namespace aegis::tools

#endif  // AEGIS_TOOLS_CLIENTS_MISSIONSCENARIO_HPP_
