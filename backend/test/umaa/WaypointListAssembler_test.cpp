#include "aegis/umaa/WaypointListAssembler.hpp"

#include <gtest/gtest.h>

#include <array>
#include <optional>

using ListElement = UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement;

static std::array<uint8_t, 16> guidWith(uint8_t last) {
  std::array<uint8_t, 16> guid{};
  guid[15] = last;
  return guid;
}

static ::UMAA::Common::Measurement::DateTime at(int64_t seconds) {
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(seconds);
  return stamp;
}

static ListElement makeWaypoint(uint8_t elementLast, const char* name, std::optional<uint8_t> nextLast) {
  ::UMAA::MM::BaseType::WaypointType waypoint;
  ::UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(42.0 + elementLast);
  position.geodeticLongitude(-80.0);
  waypoint.position(position);
  waypoint.name(std::string(name));
  waypoint.waypointID(guidWith(static_cast<uint8_t>(elementLast + 0x40U)));
  ::UMAA::Common::Distance::DistanceRequirementType captureRadius;
  captureRadius.distance(10.0);
  waypoint.captureRadius(captureRadius);

  ListElement element;
  element.element(waypoint);
  element.listID(guidWith(0x01U));
  element.elementID(guidWith(elementLast));
  element.elementTimestamp(at(100));
  if (nextLast.has_value()) {
    element.nextElementID(guidWith(nextLast.value()));
  }
  return element;
}

static ::UMAA::Common::LargeListMetadata makeMetadata(int32_t size, uint8_t startLast, uint8_t updateLast) {
  ::UMAA::Common::LargeListMetadata metadata;
  metadata.listID(guidWith(0x01U));
  metadata.startingElementID(guidWith(startLast));
  metadata.updateElementID(guidWith(updateLast));
  metadata.updateElementTimestamp(at(100));
  metadata.size(size);
  return metadata;
}

TEST(WaypointListAssemblerTest, OrdersByTheLinkedListNotByArrival) {
  // GIVEN: three waypoints arriving in scrambled order -- WP3, WP1, WP2
  aegis::umaa::WaypointListAssembler assembler;
  assembler.receiveElement(makeWaypoint(0x12U, "WP3", std::nullopt));
  assembler.receiveElement(makeWaypoint(0x10U, "WP1", 0x11U));
  assembler.receiveElement(makeWaypoint(0x11U, "WP2", 0x12U));

  // WHEN: the metadata lands
  const std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> waypoints =
      assembler.applyMetadata(makeMetadata(3, 0x10U, 0x12U));

  // THEN: order follows nextElementID from startingElementID -- arrival order
  // would silently mislabel "which waypoint is next"
  ASSERT_TRUE(waypoints.has_value());
  ASSERT_EQ(waypoints.value().size(), 3U);
  EXPECT_EQ(waypoints.value()[0].name().value(), "WP1");
  EXPECT_EQ(waypoints.value()[1].name().value(), "WP2");
  EXPECT_EQ(waypoints.value()[2].name().value(), "WP3");
}

TEST(WaypointListAssemblerTest, BrokenChainReturnsNullopt) {
  // GIVEN: a chain whose middle link names a missing element
  aegis::umaa::WaypointListAssembler assembler;
  assembler.receiveElement(makeWaypoint(0x10U, "WP1", 0x99U));
  assembler.receiveElement(makeWaypoint(0x12U, "WP3", std::nullopt));

  // WHEN: the metadata claims two elements
  const std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> waypoints =
      assembler.applyMetadata(makeMetadata(2, 0x10U, 0x12U));

  // THEN: no list -- the caller keeps last-good rather than showing a
  // truncated route as if it were whole
  EXPECT_FALSE(waypoints.has_value());
}

TEST(WaypointListAssemblerTest, CyclicChainTerminatesWithNullopt) {
  // GIVEN: two waypoints pointing at each other
  aegis::umaa::WaypointListAssembler assembler;
  assembler.receiveElement(makeWaypoint(0x10U, "WP1", 0x11U));
  assembler.receiveElement(makeWaypoint(0x11U, "WP2", 0x10U));

  // WHEN: the walk runs
  const std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> waypoints =
      assembler.applyMetadata(makeMetadata(2, 0x10U, 0x11U));

  // THEN: the cycle is detected and rejected -- not an infinite loop
  EXPECT_FALSE(waypoints.has_value());
}

TEST(WaypointListAssemblerTest, LateElementCompletesTheList) {
  // GIVEN: metadata that arrived before its second element
  aegis::umaa::WaypointListAssembler assembler;
  assembler.receiveElement(makeWaypoint(0x10U, "WP1", 0x11U));
  EXPECT_FALSE(assembler.applyMetadata(makeMetadata(2, 0x10U, 0x11U)).has_value());

  // WHEN: the missing element lands and the metadata is retried
  assembler.receiveElement(makeWaypoint(0x11U, "WP2", std::nullopt));
  const std::optional<std::vector<::UMAA::MM::BaseType::WaypointType>> waypoints =
      assembler.applyMetadata(makeMetadata(2, 0x10U, 0x11U));

  // THEN: the ordered list completes
  ASSERT_TRUE(waypoints.has_value());
  EXPECT_EQ(waypoints.value().size(), 2U);
}
