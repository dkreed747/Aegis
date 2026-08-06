#ifndef AEGIS_DDS_BUILTINDISCOVERYREADER_HPP_
#define AEGIS_DDS_BUILTINDISCOVERYREADER_HPP_

#include <dds/dds.h>

#include <atomic>
#include <cstdint>
#include <memory>

#include "aegis/core/IDrainable.hpp"
#include "aegis/core/IMonotonicClock.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/health/DiscoveryInventory.hpp"

namespace aegis::dds {

//! \brief Watches DCPSPublication on the SHARED participant via the C API --
//! the ddscxx PSM does not expose builtin readers, and a second participant
//! would add a row to everyone else's discovery table, which a passive
//! monitor must not do.
//!
//! Threading follows ListeningReader's contract exactly: the C listener
//! callback only sets a flag and signals; drain() on the dispatch thread
//! takes, filters and feeds the inventory. Because the inventory is written
//! here and read at flush time on the same thread, it needs no locks.
//!
//! Filters: DCPS* topics (the builtin plumbing itself) and this process's own
//! participant -- but deliberately NOT other in-process participants, so an
//! accidental LogReport writer created by a stray UMAA_LOG_* macro shows up
//! in the health table instead of being conveniently invisible.
class BuiltinDiscoveryReader : public core::IDrainable {
 public:
  BuiltinDiscoveryReader(DdsParticipant* participant, core::SampleDispatcher* dispatcher,
                         std::shared_ptr<core::IMonotonicClock> clock, health::DiscoveryInventory* inventory);
  ~BuiltinDiscoveryReader() override;

  BuiltinDiscoveryReader(const BuiltinDiscoveryReader&) = delete;
  BuiltinDiscoveryReader& operator=(const BuiltinDiscoveryReader&) = delete;

  void start();
  void stop();

  //! \brief Dispatch thread only.
  std::size_t drain() override;

 private:
  static void onDataAvailableTrampoline(dds_entity_t reader, void* argument);

  DdsParticipant* participant_;
  core::SampleDispatcher* dispatcher_;
  std::shared_ptr<core::IMonotonicClock> clock_;
  health::DiscoveryInventory* inventory_;
  dds_entity_t reader_ = 0;
  dds_instance_handle_t selfParticipantHandle_ = 0U;
  std::atomic<bool> running_{false};
  std::atomic<bool> pending_{false};
};

}  // namespace aegis::dds

#endif  // AEGIS_DDS_BUILTINDISCOVERYREADER_HPP_
