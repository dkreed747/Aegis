#include "aegis/umaa/MissionComposer.hpp"

#include <set>
#include <utility>

namespace aegis::umaa {

static const uint64_t kNanosPerSecond = 1000000000ULL;
static const uint64_t kTerminalRetainNs = 60ULL * kNanosPerSecond;

MissionComposer::MissionComposer(SpecializationIndex* index, ObjectiveTracker* tracker, ObjectivePool* pool)
    : index_(index), tracker_(tracker), pool_(pool) {}

void MissionComposer::updateConditionals(const state::VehicleId& vehicle, std::vector<ConditionalRef> refs) {
  inputs_[vehicle].conditionals = std::move(refs);
  ++inputsVersion_;
}

void MissionComposer::compose(state::IStateSink* sink, uint64_t nowMonotonicNs, core::flt64_t specializationStaleS) {
  if (tracker_ != nullptr) {
    tracker_->evictTerminal(nowMonotonicNs, kTerminalRetainNs);
  }
  const uint64_t trackerVersion = (tracker_ != nullptr) ? tracker_->version() : 0U;
  const uint64_t poolVersion = (pool_ != nullptr) ? pool_->version() : 0U;
  if ((inputsVersion_ == composedInputsVersion_) && (index_->version() == composedIndexVersion_) &&
      (trackerVersion == composedTrackerVersion_) && (poolVersion == composedPoolVersion_)) {
    return;
  }

  // Group tracked objectives by vehicle first, so vehicles with conditionals
  // but no objectives (and vice versa) still get their apply call.
  std::map<state::VehicleId, std::vector<const RawObjective*>> objectivesByVehicle;
  if (tracker_ != nullptr) {
    for (const auto& entry : tracker_->all()) {
      objectivesByVehicle[entry.second.vehicle].push_back(&entry.second);
    }
  }
  std::set<state::VehicleId> vehicles;
  for (const auto& entry : inputs_) {
    vehicles.insert(entry.first);
  }
  for (const auto& entry : objectivesByVehicle) {
    vehicles.insert(entry.first);
  }

  std::set<std::string> referencedIds;
  for (const state::VehicleId& vehicle : vehicles) {
    std::vector<state::RenderableFeature> features;
    const auto inputs = inputs_.find(vehicle);
    if (inputs != inputs_.end()) {
      for (const ConditionalRef& ref : inputs->second.conditionals) {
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
    }

    std::vector<state::ObjectiveState> objectives;
    const auto tracked = objectivesByVehicle.find(vehicle);
    if (tracked != objectivesByVehicle.end()) {
      for (const RawObjective* raw : tracked->second) {
        state::ObjectiveState objective;
        objective.missionId = raw->missionId;
        objective.objectiveId = raw->objectiveId;
        objective.taskId = raw->taskId;
        objective.state = raw->stateWord;
        objective.feedback = raw->feedback;
        objective.startEpochNs = raw->startEpochNs;
        objective.endEpochNs = raw->endEpochNs;
        objective.receptionMonotonicNs = raw->receptionMonotonicNs;
        objective.sourceEpochNs = raw->sourceEpochNs;

        const ObjectiveMeta* meta = (pool_ != nullptr) ? pool_->find(raw->objectiveId.toString()) : nullptr;
        if (meta != nullptr) {
          objective.name = meta->name;
          objective.specializationTopic = meta->specializationTopic;
          referencedIds.insert(meta->specializationId);
          const DecodedSpecialization* decoded = index_->find(meta->specializationId);
          if (decoded != nullptr) {
            state::RenderableFeature feature = decoded->fragment;
            feature.id = raw->objectiveId.toString();
            feature.label = meta->name;
            features.push_back(std::move(feature));
            objective.featureId = raw->objectiveId.toString();
          }
        }
        objectives.push_back(std::move(objective));
      }
    }

    sink->applyFeatures(vehicle, std::move(features));
    sink->applyObjectives(vehicle, std::move(objectives));
  }

  const uint64_t staleNs = static_cast<uint64_t>(specializationStaleS * static_cast<core::flt64_t>(kNanosPerSecond));
  index_->collectGarbage(nowMonotonicNs, staleNs, referencedIds);

  // Recorded AFTER the GC so its version bump does not trigger a spurious
  // recompose on the next tick.
  composedInputsVersion_ = inputsVersion_;
  composedIndexVersion_ = index_->version();
  composedTrackerVersion_ = (tracker_ != nullptr) ? tracker_->version() : 0U;
  composedPoolVersion_ = (pool_ != nullptr) ? pool_->version() : 0U;
}

}  // namespace aegis::umaa
