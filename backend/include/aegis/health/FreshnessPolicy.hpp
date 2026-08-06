#ifndef AEGIS_HEALTH_FRESHNESSPOLICY_HPP_
#define AEGIS_HEALTH_FRESHNESSPOLICY_HPP_

#include <cstdint>

#include "aegis/core/Types.hpp"
#include "aegis/health/TopicHealthRecord.hpp"

namespace aegis::health {

//! \brief Classifies a topic from its counters and its age.
//!
//! Age is the primary signal and listener events only corroborate it. DDS emits
//! no "the writer stopped publishing" event unless the writer sets a LIVELINESS
//! lease or a DEADLINE, and UMAA writers generally set neither -- so a hung but
//! still-connected writer never fires on_liveliness_changed. That is exactly
//! why the UI shows an age rather than a boolean, and why the threshold is
//! per-topic: 0.5 s is right for 24 Hz pose and absurd for a mission plan.
//!
//! Stateless free function so it is exhaustively testable with a fake clock.
//! \param discoveredWriterCount writers discovery sees on this topic, which may
//!        exceed matchedWriterCount when QoS is incompatible.
TopicLiveness evaluateLiveness(const TopicHealthRecord& record,
                               uint64_t nowMonotonicNs,
                               int32_t discoveredWriterCount);

//! \brief Seconds since the last sample, or a negative value if none yet.
core::flt64_t ageSeconds(const TopicHealthRecord& record,
                         uint64_t nowMonotonicNs);

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_FRESHNESSPOLICY_HPP_
