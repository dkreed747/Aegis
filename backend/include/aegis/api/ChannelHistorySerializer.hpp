#ifndef AEGIS_API_CHANNELHISTORYSERIALIZER_HPP_
#define AEGIS_API_CHANNELHISTORYSERIALIZER_HPP_

#include <cstdint>
#include <string>
#include <vector>

#include "aegis/state/ChannelSeries.hpp"

namespace aegis::api {

struct ChannelWindow {
  std::string id;
  uint64_t sequence = 0U;
  std::vector<state::ChannelSeries::Sample> samples;
};

//! \brief GET /api/v1/vehicles/{id}/channels/history.
//!
//! agg=minmax buckets each channel into ~points [min,max] pairs -- a 220 px
//! sparkline has no use for 3600 raw samples, and min/max per bucket is the
//! one aggregation that cannot hide a spike. agg=raw returns the samples as
//! they are.
std::string serializeChannelHistory(const std::string& vehicleText, int64_t fromMs, int64_t toMs, uint32_t points,
                                    bool minMax, const std::vector<ChannelWindow>& windows);

}  // namespace aegis::api

#endif  // AEGIS_API_CHANNELHISTORYSERIALIZER_HPP_
