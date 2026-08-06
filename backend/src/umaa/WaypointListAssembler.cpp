#include "aegis/umaa/WaypointListAssembler.hpp"

#include <map>
#include <string>

#include "LargeList.h"
#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

using ListElement = ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement;
using WaypointList = ::arlcore::umaa::LargeList<::UMAA::MM::BaseType::WaypointType, ListElement>;

class WaypointListAssembler::Impl {
 public:
  WaypointList& listFor(const std::array<uint8_t, 16>& listId) {
    const std::string key = toGuid(listId).toString();
    auto it = lists_.find(key);
    if (it == lists_.end()) {
      it = lists_.emplace(key, WaypointList(::arlcore::NumericGuid(listId))).first;
    }
    return it->second;
  }

  std::map<std::string, WaypointList> lists_;
};

WaypointListAssembler::WaypointListAssembler() : impl_(new Impl()) {}

WaypointListAssembler::~WaypointListAssembler() = default;

void WaypointListAssembler::receiveElement(const ListElement& element) {
  impl_->listFor(element.listID()).receive(element);
}

void WaypointListAssembler::disposeElement(const ListElement& element) {
  impl_->listFor(element.listID()).dispose(element);
}

std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> WaypointListAssembler::applyMetadata(
    const ::UMAA::Common::LargeListMetadata& metadata) {
  WaypointList& list = impl_->listFor(metadata.listID());
  const ::arlcore::umaa::LargeListResult<::UMAA::MM::BaseType::WaypointType> result = list.receive(metadata);

  if (result.status == ::arlcore::umaa::LargeListStatus::EMPTY_LIST) {
    return std::vector<::UMAA::MM::BaseType::WaypointType>();
  }
  if (result.status != ::arlcore::umaa::LargeListStatus::VALID_LIST) {
    return std::nullopt;
  }
  const std::shared_ptr<const std::list<::UMAA::MM::BaseType::WaypointType>> ordered = result.list.lock();
  if (ordered == nullptr) {
    return std::nullopt;
  }
  return std::vector<::UMAA::MM::BaseType::WaypointType>(ordered->begin(), ordered->end());
}

}  // namespace aegis::umaa
