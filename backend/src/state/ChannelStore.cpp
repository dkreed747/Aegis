#include "aegis/state/ChannelStore.hpp"

namespace aegis::state {

ChannelStore::ChannelStore(uint32_t capacityPerChannel)
    : capacityPerChannel_((capacityPerChannel == 0U) ? 1U : capacityPerChannel) {}

ChannelStore::Bank& ChannelStore::bankFor(const VehicleId& vehicle) {
  Bank& bank = banks_[vehicle];
  if (bank.series.empty()) {
    bank.series.reserve(channel::kCount);
    for (uint32_t i = 0U; i < channel::kCount; ++i) {
      bank.series.emplace_back(capacityPerChannel_);
    }
  }
  return bank;
}

void ChannelStore::append(const VehicleId& vehicle, uint32_t channelIndex, int64_t tMs, core::flt32_t value) {
  if (channelIndex >= channel::kCount) {
    return;
  }
  std::scoped_lock lock(mutex_);
  bankFor(vehicle).series[channelIndex].append(tMs, value);
}

std::vector<ChannelSeries::Sample> ChannelStore::copyWindow(const VehicleId& vehicle, uint32_t channelIndex,
                                                            int64_t fromMs, int64_t toMs) const {
  if (channelIndex >= channel::kCount) {
    return {};
  }
  std::scoped_lock lock(mutex_);
  const auto it = banks_.find(vehicle);
  if ((it == banks_.end()) || it->second.series.empty()) {
    return {};
  }
  return it->second.series[channelIndex].copyWindow(fromMs, toMs);
}

uint64_t ChannelStore::lastSequence(const VehicleId& vehicle, uint32_t channelIndex) const {
  if (channelIndex >= channel::kCount) {
    return 0U;
  }
  std::scoped_lock lock(mutex_);
  const auto it = banks_.find(vehicle);
  if ((it == banks_.end()) || it->second.series.empty()) {
    return 0U;
  }
  return it->second.series[channelIndex].lastSequence();
}

}  // namespace aegis::state
