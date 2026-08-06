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
#include "aegis/state/ChannelStore.hpp"
#include "aegis/state/IStateSink.hpp"
#include "aegis/state/MonitorSnapshot.hpp"

namespace aegis::state {

struct StateStoreConfig {
  uint32_t channelCapacity = 3600U;
  //! Maximum pose/velocity reception skew for deriving body-frame
  //! surge/sway/heave. Outside it the channels get a gap, never a value
  //! computed against a stale attitude.
  int64_t derivedMaxSkewMs = 100;
};

//! \brief Per-vehicle mission state, and the source of published snapshots.
//!
//! Writes arrive only on the dispatch thread, so the write path needs no
//! locks. The two exceptions are the published-snapshot pointer (mutex held
//! for a shared_ptr copy) and the channel rings (their own short mutex,
//! because HTTP threads read windows for /channels/history).
//!
//! Scalar updates are COALESCED: observers are never notified per sample; the
//! dispatcher calls flush() at the publish rate and between flushes telemetry
//! is simply overwritten. Channel rings are the exception -- every sample is
//! appended, because the sparkline needs exactly the samples the flush skips.
class StateStore : public IStateSink {
 public:
  using HealthProvider = std::function<std::vector<health::TopicHealthRecord>()>;

  explicit StateStore(std::shared_ptr<core::IMonotonicClock> clock, StateStoreConfig config = StateStoreConfig());

  void applyPose(const VehicleId& vehicle, const PoseSample& pose) override;
  void applySpeed(const VehicleId& vehicle, const SpeedSample& speed) override;
  void applyVelocity(const VehicleId& vehicle, const VelocitySample& velocity) override;
  void applySasStatus(const VehicleId& vehicle, const core::Guid& payloadId, const SasStatusSample& status) override;
  void applySasConfig(const VehicleId& vehicle, const core::Guid& payloadId, const SasConfigSample& config) override;
  void applyFeatures(const VehicleId& vehicle, std::vector<RenderableFeature> features) override;
  void applyObjectives(const VehicleId& vehicle, std::vector<ObjectiveState> objectives) override;

  void setDisplayName(const VehicleId& vehicle, const std::string& name);
  void setHealthProvider(HealthProvider provider);

  //! \brief Dispatch thread. Rebuilds the published snapshot if anything moved.
  void flush(uint64_t nowMonotonicNs);

  //! \brief Safe from any thread. Returns an immutable snapshot.
  std::shared_ptr<const MonitorSnapshot> snapshot() const;

  //! \brief The channel rings, shared with the /channels/history handler.
  std::shared_ptr<ChannelStore> channelStore() const;

 private:
  struct PayloadRecord {
    std::optional<std::string> nameUri;
    std::string state = "OFFLINE";
    std::optional<std::string> autoOffMode;
    uint64_t lastStatusMonotonicNs = 0U;
  };

  struct VehicleRecord {
    std::string displayName;
    std::optional<PoseSample> pose;
    std::array<std::optional<ChannelValue>, channel::kCount> latestChannels{};
    std::map<std::string, PayloadRecord> payloads;
    std::shared_ptr<const std::vector<RenderableFeature>> features;
    std::shared_ptr<const std::vector<ObjectiveState>> objectives;
    uint64_t stateSeq = 0U;
    bool kinematicsDirty = true;
    bool stateDirty = false;
    std::shared_ptr<const VehicleView> published;
  };

  VehicleRecord& recordFor(const VehicleId& vehicle);
  void appendChannel(VehicleRecord& record, const VehicleId& vehicle, uint32_t channelIndex, uint64_t receptionNs,
                     core::flt64_t value);

  std::shared_ptr<core::IMonotonicClock> clock_;
  StateStoreConfig config_;
  std::shared_ptr<ChannelStore> channelStore_;
  std::map<VehicleId, VehicleRecord> vehicles_;
  HealthProvider healthProvider_;
  uint64_t sequence_ = 0U;

  mutable std::mutex snapshotMutex_;
  std::shared_ptr<const MonitorSnapshot> current_;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_STATESTORE_HPP_
