#include "aegis/umaa/UmaaIdentity.hpp"

static const int64_t kNanosPerSecond = 1000000000LL;

namespace aegis::umaa {

core::Guid toGuid(const std::array<uint8_t, 16>& bytes) {
  core::Guid::Bytes copy{};
  for (std::size_t i = 0U; i < copy.size(); ++i) {
    copy[i] = bytes[i];
  }
  return core::Guid(copy);
}

int64_t toEpochNanos(const ::UMAA::Common::Measurement::DateTime& timestamp) {
  return (static_cast<int64_t>(timestamp.seconds()) * kNanosPerSecond) + static_cast<int64_t>(timestamp.nanoseconds());
}

state::VehicleId vehicleFromSaSource(const ::UMAA::Common::IdentifierType& source) {
  return state::VehicleId(toGuid(source.id()), toGuid(source.parentID()));
}

state::VehicleId vehicleFromServiceSource(const ::UMAA::Common::IdentifierType& source) {
  return state::VehicleId(toGuid(source.parentID()));
}

}  // namespace aegis::umaa
