#ifndef AEGIS_UMAA_SPECIALIZATIONINDEX_HPP_
#define AEGIS_UMAA_SPECIALIZATIONINDEX_HPP_

#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "aegis/state/RenderableFeature.hpp"

namespace aegis::umaa {

//! \brief One decoded specialization, keyed by its specializationReferenceID.
struct DecodedSpecialization {
  state::RenderableFeature fragment;
  int64_t referenceEpochNs = 0;
  uint64_t receptionMonotonicNs = 0U;
};

//! \brief The decoded-specialization table -- GLOBAL, not per-vehicle,
//! because specializations carry no vehicle on the wire; the join to a
//! vehicle happens at composition through the source-keyed report that
//! references them.
//!
//! Dispatch-thread-only (handlers write in drain, the composer reads at
//! tick), so it needs no locks. The version counter is what lets the
//! composer skip recomposition when nothing moved.
class SpecializationIndex {
 public:
  void upsert(const std::string& referenceId, DecodedSpecialization spec);
  void remove(const std::string& referenceId);
  const DecodedSpecialization* find(const std::string& referenceId) const;

  uint64_t version() const;
  std::size_t size() const;

  //! \brief Evicts entries that no current conditional or objective
  //! references AND that have gone stale. Referenced entries are never
  //! evicted: last-good must survive a publisher restart.
  void collectGarbage(uint64_t nowMonotonicNs, uint64_t staleAfterNs, const std::set<std::string>& referencedIds);

 private:
  std::map<std::string, DecodedSpecialization> byReferenceId_;
  uint64_t version_ = 0U;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SPECIALIZATIONINDEX_HPP_
