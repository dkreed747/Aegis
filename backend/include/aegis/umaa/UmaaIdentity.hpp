#ifndef AEGIS_UMAA_UMAAIDENTITY_HPP_
#define AEGIS_UMAA_UMAAIDENTITY_HPP_

#include <array>
#include <cstdint>

#include "UMAA/Common/IdentifierType.hpp"
#include "UMAA/Common/Measurement/Measurements.hpp"
#include "aegis/core/Guid.hpp"
#include "aegis/core/Types.hpp"
#include "aegis/state/VehicleId.hpp"

namespace aegis::umaa {

constexpr core::flt64_t kRadiansToDegrees = 57.29577951308232;

core::Guid toGuid(const std::array<uint8_t, 16>& bytes);

//! \brief Converts UMAA epoch time to epoch nanoseconds. UMAA DateTime is
//! {int64 seconds, int32 nanoseconds}; umaa-cpp provides chrono -> DateTime
//! but no converter the other way, so Aegis adds one.
int64_t toEpochNanos(const ::UMAA::Common::Measurement::DateTime& timestamp);

//! \brief The vehicle a report belongs to: parentID when set, else id.
//!
//! UMAA's IdentifierType.parentID names the parent entity of the reporting
//! service, which for any service running on a platform IS the platform. One
//! rule covers both shapes: an SA report published by the platform itself
//! leaves parentID unset and falls back to id, while an MM/SEM report published
//! by a subsystem carries the platform in parentID.
//!
//! Verified against poseidon/platform/autopilot on 2026-08-06 (see aegis-#3).
//! The previous split rule -- SA keyed on id, service keyed unconditionally on
//! parentID -- attributed every report from a publisher that leaves parentID
//! unset to a phantom all-zero vehicle, which then sorted FIRST in the selector
//! and held the zones while the real vehicle held none.
state::VehicleId vehicleFromSource(const ::UMAA::Common::IdentifierType& source);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_UMAAIDENTITY_HPP_
