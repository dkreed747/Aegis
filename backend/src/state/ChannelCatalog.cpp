#include "aegis/state/ChannelCatalog.hpp"

namespace aegis::state {

static const ChannelInfo kChannels[channel::kCount] = {
    {"roll", "Roll", "deg"},
    {"pitch", "Pitch", "deg"},
    {"yaw", "Yaw", "deg"},
    {"rollRate", "RollRate", "deg/s"},
    {"pitchRate", "PitchRate", "deg/s"},
    {"yawRate", "YawRate", "deg/s"},
    {"sog", "Speed over ground", "m/s"},
    {"stw", "Speed through water", "m/s"},
    {"depth", "Depth", "m"},
    {"altitude", "Altitude", "m"},
    {"surge", "Surge", "m/s"},
    {"sway", "Sway", "m/s"},
    {"heave", "Heave", "m/s"},
};

const ChannelInfo& channelInfo(uint32_t index) { return kChannels[index % channel::kCount]; }

int32_t channelIndexOf(const std::string& id) {
  for (uint32_t i = 0U; i < channel::kCount; ++i) {
    if (id == kChannels[i].id) {
      return static_cast<int32_t>(i);
    }
  }
  return -1;
}

}  // namespace aegis::state
