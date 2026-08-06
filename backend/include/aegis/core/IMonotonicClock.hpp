#ifndef AEGIS_CORE_IMONOTONICCLOCK_HPP_
#define AEGIS_CORE_IMONOTONICCLOCK_HPP_

#include <cstdint>

namespace aegis::core {

//! \brief Injectable monotonic time source.
//!
//! Every age and staleness computation takes one of these, so the whole
//! freshness model is testable with a mock instead of with sleeps. In replay
//! the implementation is the replay cursor, which is what makes the
//! topic-health ages correct while scrubbing with no extra code.
class IMonotonicClock {
 public:
  virtual ~IMonotonicClock() = default;
  virtual uint64_t nowNanos() const = 0;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_IMONOTONICCLOCK_HPP_
