#ifndef AEGIS_UMAA_MISSIONCOMPOSER_HPP_
#define AEGIS_UMAA_MISSIONCOMPOSER_HPP_

#include <cstdint>
#include <map>
#include <vector>

#include "aegis/core/Types.hpp"
#include "aegis/state/IStateSink.hpp"
#include "aegis/umaa/ConditionalSetAssembler.hpp"
#include "aegis/umaa/ObjectivePool.hpp"
#include "aegis/umaa/ObjectiveTracker.hpp"
#include "aegis/umaa/SpecializationIndex.hpp"

namespace aegis::umaa {

//! \brief The single place conditionals and objectives are joined with
//! decoded specializations and pushed into the state sink.
//!
//! Runs at tick time on the dispatch thread, gated on version counters so
//! applyFeatures/applyObjectives fire only when an input actually changed --
//! which is what keeps the wire's stateSeq meaningful. Anything whose
//! specialization is not decoded still ships as a decoded:false passthrough
//! carrying its name, id and topic string; an objective absent from the pool
//! (no mission-plan publisher on the bus) degrades to its key and state.
class MissionComposer {
 public:
  MissionComposer(SpecializationIndex* index, ObjectiveTracker* tracker = nullptr, ObjectivePool* pool = nullptr);

  //! \brief Dispatch thread (drain): the ConditionalReport runtime delivers a
  //! freshly VALID set for one vehicle.
  void updateConditionals(const state::VehicleId& vehicle, std::vector<ConditionalRef> refs);

  //! \brief Dispatch thread (tick): recompose if anything moved, GC the index
  //! and evict aged-out terminal objectives.
  void compose(state::IStateSink* sink, uint64_t nowMonotonicNs, core::flt64_t specializationStaleS);

 private:
  struct VehicleInputs {
    std::vector<ConditionalRef> conditionals;
  };

  SpecializationIndex* index_;
  ObjectiveTracker* tracker_;
  ObjectivePool* pool_;
  std::map<state::VehicleId, VehicleInputs> inputs_;
  uint64_t inputsVersion_ = 0U;
  uint64_t composedInputsVersion_ = 0U;
  uint64_t composedIndexVersion_ = 0U;
  uint64_t composedTrackerVersion_ = 0U;
  uint64_t composedPoolVersion_ = 0U;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_MISSIONCOMPOSER_HPP_
