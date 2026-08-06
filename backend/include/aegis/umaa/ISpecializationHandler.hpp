#ifndef AEGIS_UMAA_ISPECIALIZATIONHANDLER_HPP_
#define AEGIS_UMAA_ISPECIALIZATIONHANDLER_HPP_

#include <memory>
#include <string>

#include "aegis/core/IMonotonicClock.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/Types.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/health/HealthRegistry.hpp"
#include "aegis/umaa/SpecializationIndex.hpp"

namespace aegis::umaa {

//! \brief Everything a specialization handler needs to spin up its readers.
//! Raw pointers are non-owning; the daemon guarantees lifetimes.
struct SpecializationContext {
  dds::DdsParticipant* participant = nullptr;
  core::SampleDispatcher* dispatcher = nullptr;
  std::shared_ptr<core::IMonotonicClock> clock;
  health::HealthRegistry* healthRegistry = nullptr;
  SpecializationIndex* index = nullptr;
  core::flt64_t staleAfterS = 30.0;
};

//! \brief One specialization the build can decode. Registered once at
//! startup, keyed by the UMAA topic-name string; its readers are created
//! LAZILY on first sight of that string on the bus.
//!
//! THE extension point: supporting one more specialization is one
//! implementation of this interface plus one registerHandler line.
class ISpecializationHandler {
 public:
  virtual ~ISpecializationHandler() = default;

  //! \brief The UMAA topic-name constant, never a hand-typed literal.
  virtual const std::string& specializationTopic() const = 0;

  //! \brief Called by the registry on the dispatch thread, OUTSIDE any drain
  //! (tick time), so creating and registering readers here cannot deadlock
  //! against the dispatcher's drain lock.
  virtual void createReaders(const SpecializationContext& context) = 0;

  virtual void stop() = 0;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_ISPECIALIZATIONHANDLER_HPP_
