#ifndef AEGIS_CORE_WALLCLOCK_HPP_
#define AEGIS_CORE_WALLCLOCK_HPP_

#include <cstdint>

namespace aegis::core {

//! \brief UTC wall-clock epoch nanoseconds. Channel timestamps and snapshot
//! generation times use this one function so they stay comparable.
int64_t wallClockEpochNanos();

}  // namespace aegis::core

#endif  // AEGIS_CORE_WALLCLOCK_HPP_
