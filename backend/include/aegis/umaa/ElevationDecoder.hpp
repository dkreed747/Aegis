#ifndef AEGIS_UMAA_ELEVATIONDECODER_HPP_
#define AEGIS_UMAA_ELEVATIONDECODER_HPP_

#include "UMAA/Common/Measurement/ElevationVariantType.hpp"
#include "aegis/state/RenderableFeature.hpp"

namespace aegis::umaa {

//! \brief ElevationVariantType (5-way union) -> {meters, reference frame}.
//!
//! Four arms carry .altitude(); the DEPTH arm alone carries .depth() -- the
//! naming inconsistency lives here and nowhere else. The value ships raw with
//! its reference; the frontend formats "0 m depth" vs "2 m above floor" and
//! must render the geodetic/MSL/AGL arms sensibly too.
state::Elevation decodeElevation(const ::UMAA::Common::Measurement::ElevationVariantType& elevation);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_ELEVATIONDECODER_HPP_
