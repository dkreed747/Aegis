#ifndef AEGIS_HEALTH_WRITERIDENTITY_HPP_
#define AEGIS_HEALTH_WRITERIDENTITY_HPP_

#include <cstdint>
#include <string>

namespace aegis::health {

//! \brief A remote DataWriter as seen by discovery or by reader matching.
struct WriterIdentity {
  std::string guid;
  std::string participantGuid;
  //! Cyclone EntityName QoS. Frequently empty; do not rely on it for identity.
  std::string entityName;
  std::string topicName;
  std::string typeName;
  bool alive = true;
  uint64_t firstSeenMonotonicNs = 0U;
  uint64_t lastSeenMonotonicNs = 0U;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_WRITERIDENTITY_HPP_
