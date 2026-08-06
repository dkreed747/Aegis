#include "aegis/core/SteadyMonotonicClock.hpp"

#include <chrono>

namespace aegis::core {

uint64_t SteadyMonotonicClock::nowNanos() const {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const std::chrono::nanoseconds since =
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          now.time_since_epoch());
  return static_cast<uint64_t>(since.count());
}

}  // namespace aegis::core
