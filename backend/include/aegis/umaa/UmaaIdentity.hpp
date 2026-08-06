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

//! \brief SA report sources: source.id IS the vehicle.
state::VehicleId vehicleFromSaSource(const ::UMAA::Common::IdentifierType& source);

//! \brief MM/SEM service sources: source.id is the SERVICE and source.parentID
//! is the vehicle it runs on. VehicleId equality keys on id alone, so the
//! result unifies with pose-created vehicles.
//! TODO(aegis-#2): verify this association rule against a real vehicle
//! capture; deployments could key subsystems differently.
state::VehicleId vehicleFromServiceSource(const ::UMAA::Common::IdentifierType& source);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_UMAAIDENTITY_HPP_
