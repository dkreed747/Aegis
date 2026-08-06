#include "aegis/core/WallClock.hpp"

#include <chrono>

namespace aegis::core {

int64_t wallClockEpochNanos() {
  const std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
  return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count());
}

}  // namespace aegis::core
