#include "aegis/umaa/ElevationDecoder.hpp"

namespace aegis::umaa {

state::Elevation decodeElevation(const ::UMAA::Common::Measurement::ElevationVariantType& elevation) {
  const ::UMAA::Common::Measurement::ElevationVariantTypeUnion& variant = elevation.ElevationVariantTypeSubtypes();
  state::Elevation out;
  switch (variant._d()) {
    case ::UMAA::Common::Measurement::ElevationVariantTypeEnum::ALTITUDEAGLVARIANT_D:
      out.meters = variant.AltitudeAGLVariantVariant().altitude();
      out.ref = state::ElevationRef::AGL;
      return out;
    case ::UMAA::Common::Measurement::ElevationVariantTypeEnum::ALTITUDEASFVARIANT_D:
      out.meters = variant.AltitudeASFVariantVariant().altitude();
      out.ref = state::ElevationRef::ASF;
      return out;
    case ::UMAA::Common::Measurement::ElevationVariantTypeEnum::ALTITUDEGEODETICVARIANT_D:
      out.meters = variant.AltitudeGeodeticVariantVariant().altitude();
      out.ref = state::ElevationRef::GEODETIC;
      return out;
    case ::UMAA::Common::Measurement::ElevationVariantTypeEnum::ALTITUDEMSLVARIANT_D:
      out.meters = variant.AltitudeMSLVariantVariant().altitude();
      out.ref = state::ElevationRef::MSL;
      return out;
    case ::UMAA::Common::Measurement::ElevationVariantTypeEnum::DEPTHVARIANT_D:
      out.meters = variant.DepthVariantVariant().depth();
      out.ref = state::ElevationRef::DEPTH;
      return out;
  }
  return out;
}

}  // namespace aegis::umaa
