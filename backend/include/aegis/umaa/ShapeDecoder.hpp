#ifndef AEGIS_UMAA_SHAPEDECODER_HPP_
#define AEGIS_UMAA_SHAPEDECODER_HPP_

#include <optional>

#include "UMAA/MM/BaseType/ShapeVariantType.hpp"
#include "aegis/state/RenderableFeature.hpp"

namespace aegis::umaa {

//! \brief ShapeVariantType -> normalized FeatureShape.
//!
//! The union's arm accessors THROW on a discriminator mismatch, so this is
//! the one place allowed to touch them, and it switches on _d() first. An
//! unrecognized discriminator returns nullopt rather than crashing -- a newer
//! robot may know shapes this build does not.
std::optional<state::FeatureShape> decodeShape(const ::UMAA::MM::BaseType::ShapeVariantType& shape);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SHAPEDECODER_HPP_
