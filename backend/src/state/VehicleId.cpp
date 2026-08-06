#include "aegis/state/VehicleId.hpp"

namespace aegis::state {

VehicleId::VehicleId(const core::Guid& id) : id_(id), text_(id.toString()) {}

VehicleId::VehicleId(const core::Guid& id, const core::Guid& parentId)
    : id_(id), parentId_(parentId), text_(id.toString()) {}

const core::Guid& VehicleId::id() const { return id_; }

const core::Guid& VehicleId::parentId() const { return parentId_; }

const std::string& VehicleId::text() const { return text_; }

bool VehicleId::operator==(const VehicleId& other) const {
  return id_ == other.id_;
}

bool VehicleId::operator<(const VehicleId& other) const {
  return id_ < other.id_;
}

}  // namespace aegis::state
