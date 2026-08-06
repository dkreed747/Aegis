#ifndef AEGIS_TEST_SNAPSHOTBUILDER_HPP_
#define AEGIS_TEST_SNAPSHOTBUILDER_HPP_

#include <cstdint>
#include <memory>
#include <string>

#include "aegis/state/MonitorSnapshot.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::test {

//! \brief The canonical test vehicle, matching the sim's leading GUID bytes.
inline state::VehicleId testVehicle() {
  core::Guid::Bytes bytes{};
  bytes[0] = 0x7fU;
  bytes[1] = 0x3aU;
  return state::VehicleId(core::Guid(bytes));
}

inline std::string testVehicleText() { return testVehicle().text(); }

//! \brief A one-vehicle snapshot with a full pose, shared by the serializer and
//! HTTP suites so the wire contract is asserted against one shape.
inline state::MonitorSnapshot makeSnapshot(bool withOptionals) {
  static const uint64_t kNanosPerSecond = 1000000000ULL;

  state::MonitorSnapshot snapshot;
  snapshot.sequence = 42U;
  snapshot.generatedEpochNs = 1754408541123456789LL;
  snapshot.monotonicNs = 5U * kNanosPerSecond;

  const state::VehicleId vehicle = testVehicle();
  std::shared_ptr<state::VehicleView> view = std::make_shared<state::VehicleView>();
  view->vehicle = vehicle;
  view->displayName = "UUV-01";

  state::PoseSample pose;
  pose.receptionMonotonicNs = 4U * kNanosPerSecond;
  pose.sourceEpochNs = 1754408541000000000LL;
  pose.latitudeDeg = 42.2185140123;
  pose.longitudeDeg = -80.0651710456;
  pose.yawDeg = 64.239;
  pose.courseDeg = 66.101;
  pose.rollDeg = -0.0637;
  pose.pitchDeg = -5.561;
  if (withOptionals) {
    pose.depthMeters = 0.74;
    pose.altitudeAboveFloorMeters = 17.31;
  }
  view->pose = pose;

  snapshot.vehicles.push_back(vehicle);
  snapshot.vehicleViews[vehicle] = view;
  return snapshot;
}

}  // namespace aegis::test

#endif  // AEGIS_TEST_SNAPSHOTBUILDER_HPP_
