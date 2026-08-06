#ifndef AEGIS_STATE_VEHICLEID_HPP_
#define AEGIS_STATE_VEHICLEID_HPP_

#include <string>

#include "aegis/core/Guid.hpp"
#include "aegis/core/GuidHash.hpp"

namespace aegis::state {

//! \brief Per-vehicle partition key.
//!
//! Every UMAA *Report* type carries `@key IdentifierType source`, so
//! partitioning by vehicle is free and exact. Keyed on `id` alone; `parentID`
//! is retained for display only.
// TODO(aegis-#2): confirm whether any deployment distinguishes subsystems by
// (id, parentID) rather than id alone -- getting this wrong merges or splits
// vehicles in the selector.
class VehicleId {
 public:
  VehicleId() = default;
  explicit VehicleId(const core::Guid& id);
  VehicleId(const core::Guid& id, const core::Guid& parentId);

  const core::Guid& id() const;
  const core::Guid& parentId() const;

  //! \brief Cached canonical text, for JSON and map keys.
  const std::string& text() const;

  bool operator==(const VehicleId& other) const;
  bool operator<(const VehicleId& other) const;

 private:
  core::Guid id_;
  core::Guid parentId_;
  std::string text_;
};

}  // namespace aegis::state

namespace std {

template <>
struct hash<::aegis::state::VehicleId> {
  std::size_t operator()(const ::aegis::state::VehicleId& value) const {
    return ::aegis::core::hashGuid(value.id());
  }
};

}  // namespace std

#endif  // AEGIS_STATE_VEHICLEID_HPP_
