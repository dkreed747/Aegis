#ifndef AEGIS_UMAA_MISSIONCOMPOSER_HPP_
#define AEGIS_UMAA_MISSIONCOMPOSER_HPP_

#include <cstdint>
#include <map>
#include <vector>

#include "aegis/core/Types.hpp"
#include "aegis/state/IStateSink.hpp"
#include "aegis/umaa/ConditionalSetAssembler.hpp"
#include "aegis/umaa/SpecializationIndex.hpp"

namespace aegis::umaa {

//! \brief The single place conditionals (and, from M6, objectives) are joined
//! with decoded specializations and pushed into the state sink.
//!
//! Runs at tick time on the dispatch thread, gated on version counters:
//! applyFeatures fires only when an input actually changed, which is what
//! keeps the wire's stateSeq meaningful. A conditional whose specialization
//! is not decoded (unregistered, or simply not arrived yet) still ships as a
//! decoded:false passthrough feature carrying its name, id and topic string.
class MissionComposer {
 public:
  explicit MissionComposer(SpecializationIndex* index);

  //! \brief Dispatch thread (drain): the ConditionalReport runtime delivers a
  //! freshly VALID set for one vehicle.
  void updateConditionals(const state::VehicleId& vehicle, std::vector<ConditionalRef> refs);

  //! \brief Dispatch thread (tick): recompose if anything moved, GC the index.
  void compose(state::IStateSink* sink, uint64_t nowMonotonicNs, core::flt64_t specializationStaleS);

 private:
  struct VehicleInputs {
    std::vector<ConditionalRef> conditionals;
  };

  SpecializationIndex* index_;
  std::map<state::VehicleId, VehicleInputs> inputs_;
  uint64_t inputsVersion_ = 0U;
  uint64_t composedInputsVersion_ = 0U;
  uint64_t composedIndexVersion_ = 0U;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_MISSIONCOMPOSER_HPP_
