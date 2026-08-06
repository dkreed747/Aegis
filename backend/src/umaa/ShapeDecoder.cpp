#include "aegis/umaa/ShapeDecoder.hpp"

#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

std::optional<state::FeatureShape> decodeShape(const ::UMAA::MM::BaseType::ShapeVariantType& shape) {
  const ::UMAA::MM::BaseType::ShapeVariantTypeUnion& variant = shape.ShapeVariantTypeSubtypes();
  state::FeatureShape out;
  switch (variant._d()) {
    case ::UMAA::MM::BaseType::ShapeVariantTypeEnum::POLYGONVARIANT_D: {
      const ::UMAA::MM::BaseType::PolygonVariantType& polygon = variant.PolygonVariantVariant();
      out.kind = state::ShapeKind::POLYGON;
      for (const ::UMAA::Common::Measurement::GeoPosition2D& point : polygon.referencePoints()) {
        out.points.push_back({point.geodeticLatitude(), point.geodeticLongitude()});
      }
      out.lineKind = (polygon.lineKind() == ::UMAA::Common::Enumeration::LineSegmentEnumModule::LineSegmentEnumType::RHUMB)
                         ? "RHUMB"
                         : "GREAT_CIRCLE";
      return out;
    }
    case ::UMAA::MM::BaseType::ShapeVariantTypeEnum::ELLIPSEVARIANT_D: {
      const ::UMAA::MM::BaseType::EllipseVariantType& ellipse = variant.EllipseVariantVariant();
      out.kind = state::ShapeKind::ELLIPSE;
      out.center = {ellipse.centerPosition().geodeticLatitude(), ellipse.centerPosition().geodeticLongitude()};
      out.directionDeg = ellipse.direction() * kRadiansToDegrees;
      out.semiMajorM = ellipse.semiMajorRadius();
      out.semiMinorM = ellipse.semiMinorRadius();
      return out;
    }
  }
  return std::nullopt;
}

}  // namespace aegis::umaa
