#include "aegis/umaa/RouteObjectiveHandler.hpp"

#include <gtest/gtest.h>

#include <array>
#include <optional>

#include "aegis/core/Guid.hpp"

using RouteType = UMAA::MM::BaseType::RouteObjectiveType;
using ListElement = UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement;

static std::array<uint8_t, 16> guidWith(uint8_t last) {
  std::array<uint8_t, 16> guid{};
  guid[15] = last;
  return guid;
}

static std::string guidText(uint8_t last) {
  aegis::core::Guid::Bytes bytes{};
  bytes[15] = last;
  return aegis::core::Guid(bytes).toString();
}

static ::UMAA::Common::Measurement::DateTime at(int64_t seconds) {
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(seconds);
  return stamp;
}

static ListElement makeWaypoint(uint8_t elementLast, const char* name, std::optional<uint8_t> nextLast) {
  ::UMAA::MM::BaseType::WaypointType waypoint;
  ::UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(42.22);
  position.geodeticLongitude(-80.06);
  waypoint.position(position);
  waypoint.name(std::string(name));
  waypoint.waypointID(guidWith(static_cast<uint8_t>(elementLast + 0x40U)));
  ::UMAA::Common::Distance::DistanceRequirementType captureRadius;
  captureRadius.distance(12.5);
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

static RouteType makeRoute() {
  ::UMAA::Common::LargeListMetadata metadata;
  metadata.listID(guidWith(0x01U));
  metadata.startingElementID(guidWith(0x10U));
  metadata.updateElementID(guidWith(0x11U));
  metadata.updateElementTimestamp(at(100));
  metadata.size(2);

  RouteType route;
  route.routeDescription("two legs");
  route.specializationReferenceID(guidWith(0xD7U));
  route.specializationReferenceTimestamp(at(100));
  route.waypointsListMetadata(metadata);
  return route;
}

static aegis::core::SampleMeta validMeta() {
  aegis::core::SampleMeta meta;
  meta.receptionMonotonicNs = 500U;
  meta.validData = true;
  return meta;
}

TEST(RouteObjectiveHandlerTest, ReportBeforeElementsCompletesWhenTheyArrive) {
  // GIVEN: the route report arriving FIRST (elements in flight)
  aegis::umaa::SpecializationIndex index;
  aegis::umaa::RouteObjectiveHandler handler;
  handler.onRoute(makeRoute(), validMeta(), &index);
  EXPECT_EQ(index.size(), 0U);

  // WHEN: the two waypoints land, out of order
  handler.onWaypointElement(makeWaypoint(0x11U, "WP2", std::nullopt), validMeta(), &index);
  handler.onWaypointElement(makeWaypoint(0x10U, "WP1", 0x11U), validMeta(), &index);

  // THEN: the route feature completes -- one polyline first, then a labeled
  // point per waypoint in LINK order, carrying the capture radius
  const aegis::umaa::DecodedSpecialization* decoded = index.find(guidText(0xD7U));
  ASSERT_NE(decoded, nullptr);
  const aegis::state::RenderableFeature& fragment = decoded->fragment;
  EXPECT_EQ(fragment.kindId, "objective");
  EXPECT_EQ(fragment.styleHint, "route");
  ASSERT_EQ(fragment.shapes.size(), 3U);
  EXPECT_EQ(fragment.shapes[0].kind, aegis::state::ShapeKind::POLYLINE);
  EXPECT_EQ(fragment.shapes[0].points.size(), 2U);
  EXPECT_EQ(fragment.shapes[1].kind, aegis::state::ShapeKind::POINT);
  EXPECT_EQ(fragment.shapes[1].label, "WP1");
  ASSERT_TRUE(fragment.shapes[1].radiusM.has_value());
  EXPECT_DOUBLE_EQ(fragment.shapes[1].radiusM.value(), 12.5);
  EXPECT_EQ(fragment.shapes[2].label, "WP2");
}

TEST(RouteObjectiveHandlerTest, DisposeRetiresTheRoute) {
  // GIVEN: a completed route in the index
  aegis::umaa::SpecializationIndex index;
  aegis::umaa::RouteObjectiveHandler handler;
  handler.onWaypointElement(makeWaypoint(0x10U, "WP1", 0x11U), validMeta(), &index);
  handler.onWaypointElement(makeWaypoint(0x11U, "WP2", std::nullopt), validMeta(), &index);
  handler.onRoute(makeRoute(), validMeta(), &index);
  ASSERT_EQ(index.size(), 1U);

  // WHEN: the route instance is disposed (key-only)
  RouteType keyOnly;
  keyOnly.specializationReferenceID(guidWith(0xD7U));
  aegis::core::SampleMeta meta;
  meta.validData = false;
  handler.onRoute(keyOnly, meta, &index);

  // THEN: the feature is retired
  EXPECT_EQ(index.size(), 0U);
}
