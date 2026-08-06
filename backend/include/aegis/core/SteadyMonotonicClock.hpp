#ifndef AEGIS_CORE_STEADYMONOTONICCLOCK_HPP_
#define AEGIS_CORE_STEADYMONOTONICCLOCK_HPP_

#include <cstdint>

#include "aegis/core/IMonotonicClock.hpp"

namespace aegis::core {

//! \brief std::chrono::steady_clock backed monotonic clock for the live path.
class SteadyMonotonicClock : public IMonotonicClock {
 public:
  uint64_t nowNanos() const override;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_STEADYMONOTONICCLOCK_HPP_
