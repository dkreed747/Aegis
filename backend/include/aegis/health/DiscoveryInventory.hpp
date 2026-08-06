#ifndef AEGIS_HEALTH_DISCOVERYINVENTORY_HPP_
#define AEGIS_HEALTH_DISCOVERYINVENTORY_HPP_

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "aegis/health/WriterIdentity.hpp"

namespace aegis::health {

//! \brief Every DataWriter on the bus, from the DCPSPublication builtin topic.
//!
//! This is the WRITER-side truth that a purely reader-side health model cannot
//! see: a writer that exists but never matched our reader is a QoS mismatch,
//! and the difference between that and "no writers" is the single most useful
//! diagnostic a monitor can give.
//!
//! Dispatch-thread-only by design (fed by the builtin reader's drain, read at
//! flush time), so it needs no locks. Dispose samples carry only the GUID key,
//! which is why the identity is cached by GUID and the topic resolved from the
//! last alive sample on removal.
class DiscoveryInventory {
 public:
  void upsert(const WriterIdentity& writer);

  //! \brief Key-only dispose: resolves the topic from the cached entry.
  void removeByGuid(const std::string& guid);

  int32_t writerCountFor(const std::string& topicName) const;
  std::vector<WriterIdentity> writersFor(const std::string& topicName) const;

  //! \brief Distinct topic names currently carrying at least one writer.
  std::vector<std::string> topicNames() const;

  std::size_t size() const;

 private:
  std::map<std::string, WriterIdentity> byGuid_;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_DISCOVERYINVENTORY_HPP_
