#ifndef AEGIS_STATE_CHANNELCATALOG_HPP_
#define AEGIS_STATE_CHANNELCATALOG_HPP_

#include <cstdint>
#include <string>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief The 13 sparkline channels, in wire order. The store appends by
//! these indices and the serializer emits hello.channelOrder from the same
//! table, so the positional contract cannot drift between them.
namespace channel {
constexpr uint32_t kRoll = 0U;
constexpr uint32_t kPitch = 1U;
constexpr uint32_t kYaw = 2U;
constexpr uint32_t kRollRate = 3U;
constexpr uint32_t kPitchRate = 4U;
constexpr uint32_t kYawRate = 5U;
constexpr uint32_t kSog = 6U;
constexpr uint32_t kStw = 7U;
constexpr uint32_t kDepth = 8U;
constexpr uint32_t kAltitude = 9U;
constexpr uint32_t kSurge = 10U;
constexpr uint32_t kSway = 11U;
constexpr uint32_t kHeave = 12U;
constexpr uint32_t kCount = 13U;
}  // namespace channel

struct ChannelInfo {
  const char* id;
  const char* label;
  const char* unit;
};

const ChannelInfo& channelInfo(uint32_t index);

//! \brief -1 when the id is not a known channel.
int32_t channelIndexOf(const std::string& id);

//! \brief Latest value of one channel, with when it was received.
struct ChannelValue {
  core::flt32_t value = 0.0F;
  uint64_t receptionMonotonicNs = 0U;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_CHANNELCATALOG_HPP_
