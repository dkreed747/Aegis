#ifndef AEGIS_UMAA_WAYPOINTLISTASSEMBLER_HPP_
#define AEGIS_UMAA_WAYPOINTLISTASSEMBLER_HPP_

#include <memory>
#include <optional>
#include <vector>

#include "UMAA/MM/BaseType/RouteObjectiveType.hpp"

namespace aegis::umaa {

//! \brief Drives umaa-cpp's LargeList from the dispatch thread. Waypoint
//! order is a LINKED LIST on the wire (@optional nextElementID), not an
//! array index: the list walk starts at startingElementID and follows the
//! chain, and upstream detects broken chains, cycles and size mismatches --
//! all of which return nullopt here so the caller keeps last-good.
//!
//! Pimpl for the same reason as ConditionalSetAssembler: LargeList.h logs on
//! routine paths and may only be included under the PassiveLogMacros
//! override.
class WaypointListAssembler {
 public:
  WaypointListAssembler();
  ~WaypointListAssembler();

  WaypointListAssembler(const WaypointListAssembler&) = delete;
  WaypointListAssembler& operator=(const WaypointListAssembler&) = delete;

  void receiveElement(const ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement& element);
  void disposeElement(const ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement& element);

  //! \brief Engaged with the ORDERED waypoints only on a VALID (or empty)
  //! list; anything else keeps last-good.
  std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> applyMetadata(
      const ::UMAA::Common::LargeListMetadata& metadata);

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_WAYPOINTLISTASSEMBLER_HPP_
