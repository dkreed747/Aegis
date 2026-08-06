#ifndef AEGIS_STATE_MONITORSNAPSHOT_HPP_
#define AEGIS_STATE_MONITORSNAPSHOT_HPP_

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "aegis/health/TopicHealthRecord.hpp"
#include "aegis/state/PoseSample.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::state {

struct VehicleView {
  VehicleId vehicle;
  std::string displayName;
  std::optional<PoseSample> pose;
};

//! \brief An immutable, shared view of everything the API layer serves.
//!
//! Immutability is what keeps locks off the serialization path. flush() builds
//! a new snapshot off to the side, sharing unchanged sub-objects by pointer,
//! then swaps one shared_ptr under a mutex held for a refcount bump. A reader
//! then holds an object that can never change and serializes it with no
//! synchronization at all -- structurally, not by discipline.
struct MonitorSnapshot {
  uint64_t sequence = 0U;
  int64_t generatedEpochNs = 0;
  //! Monotonic instant this snapshot was built. Ages are derived against this
  //! rather than stored per view, so a vehicle that goes quiet keeps ageing
  //! correctly even though its view is shared unchanged from the last flush.
  uint64_t monotonicNs = 0U;
  std::vector<VehicleId> vehicles;
  std::map<VehicleId, std::shared_ptr<const VehicleView>> vehicleViews;
  std::shared_ptr<const std::vector<health::TopicHealthRecord>> health;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_MONITORSNAPSHOT_HPP_
