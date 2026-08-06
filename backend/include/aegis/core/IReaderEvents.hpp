#ifndef AEGIS_CORE_IREADEREVENTS_HPP_
#define AEGIS_CORE_IREADEREVENTS_HPP_

#include <cstdint>

namespace aegis::core {

struct MatchEvent {
  //! Writers currently matched: discovery succeeded AND QoS is compatible.
  int32_t currentCount = 0;
  int32_t totalCount = 0;
  uint64_t lastWriterHandle = 0U;
};

struct LivelinessEvent {
  //! Matched writers currently asserting liveliness. Distinct from
  //! MatchEvent::currentCount -- a matched-but-not-alive writer is a process
  //! that is still discovered but has stopped publishing, which is a different
  //! fault from "nobody publishes this topic" and must look different in the
  //! UI.
  int32_t aliveCount = 0;
  int32_t notAliveCount = 0;
  uint64_t lastWriterHandle = 0U;
};

//! \brief Reader status callbacks, with no DDS type in any signature.
//!
//! Non-template and DDS-free on purpose: it keeps the health model in the
//! DDS-free library, and it means TopicHealthRecorder is testable against a
//! GMock of this interface with no participant, no discovery, and no network.
//!
//! Implementations are invoked on the Cyclone receive thread and MUST NOT
//! block, allocate meaningfully, log, or take a contended lock.
class IReaderEvents {
 public:
  virtual ~IReaderEvents() = default;

  virtual void onDataAvailable() = 0;
  virtual void onSubscriptionMatched(const MatchEvent& event) = 0;
  virtual void onLivelinessChanged(const LivelinessEvent& event) = 0;
  virtual void onSampleLost(int32_t totalCount) = 0;
  virtual void onSampleRejected(int32_t totalCount, int32_t reasonId) = 0;
  virtual void onRequestedIncompatibleQos(int32_t totalCount,
                                          int32_t lastPolicyId) = 0;
  virtual void onRequestedDeadlineMissed(int32_t totalCount) = 0;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_IREADEREVENTS_HPP_
