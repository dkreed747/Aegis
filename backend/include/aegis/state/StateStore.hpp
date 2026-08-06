#ifndef AEGIS_STATE_STATESTORE_HPP_
#define AEGIS_STATE_STATESTORE_HPP_

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "aegis/core/IMonotonicClock.hpp"
#include "aegis/health/TopicHealthRecord.hpp"
#include "aegis/state/IStateSink.hpp"
#include "aegis/state/MonitorSnapshot.hpp"

namespace aegis::state {

//! \brief Per-vehicle mission state, and the source of published snapshots.
//!
//! Writes arrive only on the dispatch thread, so the write path needs no locks.
//! The only lock in the whole data path guards the published snapshot pointer,
//! and it is held just long enough to copy a shared_ptr.
//!
//! Updates are COALESCED: observers are never notified per sample. The
//! dispatcher calls flush() at the configured publish rate, and between
//! flushes scalar telemetry is simply overwritten. At 24 Hz pose into a browser
//! that is invisible, and it removes the majority of the serialization work.
class StateStore : public IStateSink {
 public:
  using HealthProvider =
      std::function<std::vector<health::TopicHealthRecord>()>;

  explicit StateStore(std::shared_ptr<core::IMonotonicClock> clock);

  void applyPose(const VehicleId& vehicle, const PoseSample& pose) override;

  void setDisplayName(const VehicleId& vehicle, const std::string& name);
  void setHealthProvider(HealthProvider provider);

  //! \brief Dispatch thread. Rebuilds the published snapshot if anything moved.
  void flush(uint64_t nowMonotonicNs);

  //! \brief Safe from any thread. Returns an immutable snapshot.
  std::shared_ptr<const MonitorSnapshot> snapshot() const;

 private:
  struct VehicleRecord {
    std::string displayName;
    std::optional<PoseSample> pose;
    bool dirty = true;
    std::shared_ptr<const VehicleView> published;
  };

  std::shared_ptr<core::IMonotonicClock> clock_;
  std::map<VehicleId, VehicleRecord> vehicles_;
  HealthProvider healthProvider_;
  bool dirty_ = true;
  uint64_t sequence_ = 0U;

  mutable std::mutex snapshotMutex_;
  std::shared_ptr<const MonitorSnapshot> current_;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_STATESTORE_HPP_
