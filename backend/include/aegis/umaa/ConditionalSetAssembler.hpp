#ifndef AEGIS_UMAA_CONDITIONALSETASSEMBLER_HPP_
#define AEGIS_UMAA_CONDITIONALSETASSEMBLER_HPP_

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "UMAA/MM/ConditionalReport/ConditionalReportType.hpp"
#include "aegis/core/Guid.hpp"

namespace aegis::umaa {

//! \brief One conditional as the composer needs it: identity, display name
//! and the specialization triple that keys the render-model join.
struct ConditionalRef {
  core::Guid conditionalId;
  std::string name;
  core::Guid specializationId;
  int64_t specializationEpochNs = 0;
  std::string specializationTopic;
};

//! \brief Drives umaa-cpp's LargeSet directly from the dispatch thread.
//!
//! The pimpl is load-bearing: LargeSet.h calls UMAA_LOG_* macros on routine
//! paths, so it may only be included from a .cpp compiled with the
//! PassiveLogMacros override -- never from a header another target could
//! reach. Element-before-report is the NORMAL case under TRANSIENT_LOCAL
//! (the element topic often replays first), which is why elements create
//! their per-set assembler lazily.
class ConditionalSetAssembler {
 public:
  ConditionalSetAssembler();
  ~ConditionalSetAssembler();

  ConditionalSetAssembler(const ConditionalSetAssembler&) = delete;
  ConditionalSetAssembler& operator=(const ConditionalSetAssembler&) = delete;

  void receiveElement(const ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement& element);
  void disposeElement(const ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement& element);

  //! \brief Engaged only on a VALID (or empty) set. INVALID or stale metadata
  //! returns nullopt and the caller keeps its last-good value -- a
  //! half-assembled collection is never published.
  std::optional<std::vector<ConditionalRef>> applyReport(
      const ::UMAA::MM::ConditionalReport::ConditionalReportType& report);

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_CONDITIONALSETASSEMBLER_HPP_
