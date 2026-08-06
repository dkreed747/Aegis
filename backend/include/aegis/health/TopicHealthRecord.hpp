#ifndef AEGIS_HEALTH_TOPICHEALTHRECORD_HPP_
#define AEGIS_HEALTH_TOPICHEALTHRECORD_HPP_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "aegis/core/Types.hpp"
#include "aegis/health/WriterIdentity.hpp"

namespace aegis::health {

enum class TopicLiveness : uint8_t {
  //! Configured, no writer ever matched, no sample ever received. UI: red,
  //! "--".
  NEVER_SEEN,
  LIVE,
  STALE,
  DEAD,
  //! Samples were received once but every writer has since disconnected.
  NO_WRITERS,
  //! Discovery sees a writer on this topic but our reader did not match it.
  //! Almost always a QoS incompatibility; lastIncompatibleQosPolicyId names it.
  WRITER_PRESENT_NOT_MATCHED,
  //! Named in config but its UMAA type is not in the compiled catalog.
  UNSUPPORTED_TYPE
};

std::string toString(TopicLiveness liveness);

struct TopicHealthRecord {
  std::string channelId;
  std::string topicName;
  std::string typeName;
  bool configured = true;

  TopicLiveness liveness = TopicLiveness::NEVER_SEEN;

  //! Reception age, from our own clock. This is what the popover displays.
  std::optional<uint64_t> lastSampleMonotonicNs;
  //! Source-stamped time from the vehicle. Differs from reception by clock
  //! skew.
  std::optional<int64_t> lastSampleSourceEpochNs;
  int64_t lastClockSkewNs = 0;

  core::flt64_t staleAfterS = 2.0;
  core::flt64_t deadAfterS = 10.0;

  uint64_t sampleCount = 0U;
  uint64_t keyOnlySampleCount = 0U;
  //! Samples our own bounded queue shed. Reported rather than hidden, so the
  //! UI can say the monitor could not keep up instead of lying about age.
  uint64_t droppedByQueueCount = 0U;
  uint64_t readErrorCount = 0U;

  //! Discovery plus QoS compatibility succeeded.
  int32_t matchedWriterCount = 0;
  int32_t totalMatchCount = 0;
  //! Writers DCPSPublication can see for this topic, matched or not. This
  //! count disagreeing with matchedWriterCount is the QoS-mismatch diagnostic.
  int32_t discoveredWriterCount = 0;
  //! Matched writers currently asserting liveliness. umaa-cpp conflates this
  //! with the above; they answer different questions and different faults.
  int32_t aliveWriterCount = 0;
  int32_t notAliveWriterCount = 0;

  int32_t sampleLostCount = 0;
  int32_t sampleRejectedCount = 0;
  int32_t lastSampleRejectedReason = 0;
  int32_t incompatibleQosCount = 0;
  int32_t lastIncompatibleQosPolicyId = -1;
  int32_t deadlineMissedCount = 0;

  std::vector<WriterIdentity> writers;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_TOPICHEALTHRECORD_HPP_
