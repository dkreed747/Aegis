#include "aegis/health/FreshnessPolicy.hpp"

static const aegis::core::flt64_t kNanosPerSecond = 1000000000.0;

namespace aegis::health {

core::flt64_t ageSeconds(const TopicHealthRecord& record,
                         uint64_t nowMonotonicNs) {
  if (!record.lastSampleMonotonicNs.has_value()) {
    return -1.0;
  }
  const uint64_t last = record.lastSampleMonotonicNs.value();
  if (nowMonotonicNs <= last) {
    return 0.0;
  }
  return static_cast<core::flt64_t>(nowMonotonicNs - last) / kNanosPerSecond;
}

TopicLiveness evaluateLiveness(const TopicHealthRecord& record,
                               uint64_t nowMonotonicNs,
                               int32_t discoveredWriterCount) {
  if (record.liveness == TopicLiveness::UNSUPPORTED_TYPE) {
    return TopicLiveness::UNSUPPORTED_TYPE;
  }

  if (!record.configured) {
    // Discovery-only row: we do not subscribe, so age is meaningless and the
    // only fact we have is whether anyone is publishing.
    return (discoveredWriterCount > 0) ? TopicLiveness::LIVE
                                       : TopicLiveness::NO_WRITERS;
  }

  if (record.matchedWriterCount == 0) {
    if (discoveredWriterCount > 0) {
      return TopicLiveness::WRITER_PRESENT_NOT_MATCHED;
    }
    if (record.sampleCount == 0U) {
      return TopicLiveness::NEVER_SEEN;
    }
    return TopicLiveness::NO_WRITERS;
  }

  if (record.sampleCount == 0U) {
    return TopicLiveness::NEVER_SEEN;
  }

  const core::flt64_t age = ageSeconds(record, nowMonotonicNs);
  if (age > record.deadAfterS) {
    return TopicLiveness::DEAD;
  }
  if (age > record.staleAfterS) {
    return TopicLiveness::STALE;
  }
  return TopicLiveness::LIVE;
}

std::string toString(TopicLiveness liveness) {
  switch (liveness) {
    case TopicLiveness::NEVER_SEEN:
      return "NEVER_SEEN";
    case TopicLiveness::LIVE:
      return "LIVE";
    case TopicLiveness::STALE:
      return "STALE";
    case TopicLiveness::DEAD:
      return "DEAD";
    case TopicLiveness::NO_WRITERS:
      return "NO_WRITERS";
    case TopicLiveness::WRITER_PRESENT_NOT_MATCHED:
      return "WRITER_PRESENT_NOT_MATCHED";
    case TopicLiveness::UNSUPPORTED_TYPE:
      return "UNSUPPORTED_TYPE";
  }
  return "UNKNOWN";
}

}  // namespace aegis::health
