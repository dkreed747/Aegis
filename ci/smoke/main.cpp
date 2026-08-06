// Smoke test for the installed aegis package: exercise the DDS-free half of
// the API through public headers only. Exits 0 on success.
//
// Build:
//   cmake -S ci/smoke -B build-smoke -DCMAKE_PREFIX_PATH=<prefix>
//   cmake --build build-smoke && ./build-smoke/aegis-smoke

#include <iostream>
#include <memory>
#include <string>

#include "aegis/api/SnapshotSerializer.hpp"
#include "aegis/core/Guid.hpp"
#include "aegis/core/JsonWriter.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/state/StateStore.hpp"

int main() {
  aegis::core::Guid parsed;
  if (!aegis::core::Guid::tryParse("7f3a1c02-9b4e-4d21-a0f5-1122334455aa",
                                   &parsed)) {
    std::cerr << "aegis-smoke: guid parse failed" << std::endl;
    return 1;
  }

  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock =
      std::make_shared<aegis::core::SteadyMonotonicClock>();
  aegis::state::StateStore store(clock);

  const aegis::state::VehicleId vehicle(parsed);
  aegis::state::PoseSample pose;
  pose.latitudeDeg = 42.218514;
  pose.longitudeDeg = -80.065171;
  pose.yawDeg = 64.2;
  pose.receptionMonotonicNs = clock->nowNanos();
  store.applyPose(vehicle, pose);
  store.flush(clock->nowNanos());

  const std::string json =
      aegis::api::serializeSnapshot(*store.snapshot(), vehicle);
  if (json.find("7f3a1c02-9b4e-4d21-a0f5-1122334455aa") == std::string::npos) {
    std::cerr << "aegis-smoke: serialized snapshot missing vehicle id"
              << std::endl;
    return 2;
  }
  if (json.find("\"lat\":42.218514") == std::string::npos) {
    std::cerr << "aegis-smoke: serialized snapshot missing pose" << std::endl;
    return 3;
  }

  std::cout << "aegis-smoke: OK (installed package is consumable)" << std::endl;
  return 0;
}
