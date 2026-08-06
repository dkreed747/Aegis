#ifndef AEGIS_STATE_RENDERABLEFEATURE_HPP_
#define AEGIS_STATE_RENDERABLEFEATURE_HPP_

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief The normalized render model every specialization decodes into.
//!
//! The frontend renders THIS, never a UMAA type: its default renderer draws
//! any combination of the four shape kinds generically, so an unknown
//! specialization still appears on the map the day it shows up on the bus.

enum class ShapeKind : uint8_t { POINT, POLYLINE, POLYGON, ELLIPSE };

//! 1:1 with the arms of UMAA's ElevationVariantType. Carried as
//! {value, reference}; the frontend formats ("0 m depth", "2 m above floor").
enum class ElevationRef : uint8_t { DEPTH, AGL, ASF, GEODETIC, MSL };

struct GeoPoint {
  core::flt64_t latDeg = 0.0;
  core::flt64_t lonDeg = 0.0;
};

struct Elevation {
  core::flt64_t meters = 0.0;
  ElevationRef ref = ElevationRef::DEPTH;
};

struct FeatureShape {
  ShapeKind kind = ShapeKind::POLYGON;
  //! POLYGON (ring, not closed) and POLYLINE.
  std::vector<GeoPoint> points;
  //! ELLIPSE and POINT.
  GeoPoint center;
  core::flt64_t directionDeg = 0.0;
  core::flt64_t semiMajorM = 0.0;
  core::flt64_t semiMinorM = 0.0;
  //! POINT: capture radius, when the source declares one.
  std::optional<core::flt64_t> radiusM;
  //! POINT: display label (waypoint name or WP<n>).
  std::string label;
  //! POLYGON: GREAT_CIRCLE | RHUMB.
  std::string lineKind;
};

struct RenderableFeature {
  //! GUID text of the owning entity (conditionalID / objectiveID).
  std::string id;
  //! "conditional" | "objective" -- the frontend renderer registry key.
  std::string kindId;
  //! Verbatim specializationTopic string, kept for the undecoded case.
  std::string specializationTopic;
  std::string label;
  //! keepIn | keepOut | route | area | neutral
  std::string styleHint = "neutral";
  //! False for a known-but-undecoded specialization, which must still reach
  //! the UI carrying its name, id and topic. Hiding it would make the
  //! debugging console lie.
  bool decoded = false;
  std::vector<FeatureShape> shapes;
  std::optional<Elevation> ceiling;
  std::optional<Elevation> floor;
  std::vector<std::pair<std::string, std::string>> details;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_RENDERABLEFEATURE_HPP_
