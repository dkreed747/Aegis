#include "aegis/umaa/MissionComposer.hpp"

#include <set>
#include <utility>

namespace aegis::umaa {

static const uint64_t kNanosPerSecond = 1000000000ULL;

MissionComposer::MissionComposer(SpecializationIndex* index) : index_(index) {}

void MissionComposer::updateConditionals(const state::VehicleId& vehicle, std::vector<ConditionalRef> refs) {
  inputs_[vehicle].conditionals = std::move(refs);
  ++inputsVersion_;
}

void MissionComposer::compose(state::IStateSink* sink, uint64_t nowMonotonicNs,
                              core::flt64_t specializationStaleS) {
  if ((inputsVersion_ == composedInputsVersion_) && (index_->version() == composedIndexVersion_)) {
    return;
  }

  std::set<std::string> referencedIds;
  for (const auto& entry : inputs_) {
    const VehicleInputs& inputs = entry.second;
    std::vector<state::RenderableFeature> features;
    features.reserve(inputs.conditionals.size());
    for (const ConditionalRef& ref : inputs.conditionals) {
      const std::string referenceId = ref.specializationId.toString();
      referencedIds.insert(referenceId);
      const DecodedSpecialization* decoded = index_->find(referenceId);
      if (decoded != nullptr) {
        state::RenderableFeature feature = decoded->fragment;
        feature.id = ref.conditionalId.toString();
        feature.label = ref.name;
        features.push_back(std::move(feature));
      } else {
        // Known-but-undecoded must still reach the UI: name, id and the raw
        // topic string. Silently hiding it would make the console lie.
        state::RenderableFeature feature;
        feature.id = ref.conditionalId.toString();
        feature.kindId = "conditional";
        feature.specializationTopic = ref.specializationTopic;
        feature.label = ref.name;
        feature.decoded = false;
        feature.details.push_back({"specializationId", referenceId});
        features.push_back(std::move(feature));
      }
    }
    sink->applyFeatures(entry.first, std::move(features));
  }

  const uint64_t staleNs = static_cast<uint64_t>(specializationStaleS * static_cast<core::flt64_t>(kNanosPerSecond));
  index_->collectGarbage(nowMonotonicNs, staleNs, referencedIds);

  // Recorded AFTER the GC so its version bump does not trigger a spurious
  // recompose on the next tick.
  composedInputsVersion_ = inputsVersion_;
  composedIndexVersion_ = index_->version();
}

}  // namespace aegis::umaa
