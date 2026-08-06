#ifndef AEGIS_STATE_CHANNELSTORE_HPP_
#define AEGIS_STATE_CHANNELSTORE_HPP_

#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

#include "aegis/state/ChannelCatalog.hpp"
#include "aegis/state/ChannelSeries.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::state {

//! \brief Per-vehicle channel rings, shared between the dispatch thread
//! (appends, every sample -- the sparkline needs what the snapshot flush
//! coalesces away) and HTTP threads (window copies for /channels/history).
//!
//! One store-wide mutex rather than per-bank locks: appends are O(1) and
//! copies are bounded by ring capacity, so contention at tens of hertz is
//! not measurable and the simpler locking is easier to reason about.
class ChannelStore {
 public:
  explicit ChannelStore(uint32_t capacityPerChannel);

  void append(const VehicleId& vehicle, uint32_t channelIndex, int64_t tMs, core::flt32_t value);

  std::vector<ChannelSeries::Sample> copyWindow(const VehicleId& vehicle, uint32_t channelIndex, int64_t fromMs,
                                                int64_t toMs) const;

  uint64_t lastSequence(const VehicleId& vehicle, uint32_t channelIndex) const;

 private:
  struct Bank {
    std::vector<ChannelSeries> series;
  };

  Bank& bankFor(const VehicleId& vehicle);

  uint32_t capacityPerChannel_;
  mutable std::mutex mutex_;
  std::map<VehicleId, Bank> banks_;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_CHANNELSTORE_HPP_
