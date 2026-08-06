#ifndef AEGIS_CORE_SAMPLEMETA_HPP_
#define AEGIS_CORE_SAMPLEMETA_HPP_

#include <cstdint>
#include <string>

namespace aegis::core {

//! \brief Per-sample metadata, deliberately free of any DDS type.
//!
//! This is what lets the replay source feed the identical decoders as the live
//! listener path: a decoder takes (SampleType, SampleMeta, IStateSink*) and
//! cannot tell which source produced it.
struct SampleMeta {
  //! Reception instant from the source's own clock. This is the age the topic
  //! health table shows, so it is stamped at take() rather than at decode.
  uint64_t receptionMonotonicNs = 0U;

  //! The UMAA timeStamp converted to epoch nanoseconds. Compared against
  //! reception time this exposes vehicle clock skew, and can legitimately run
  //! ahead of us.
  int64_t sourceEpochNs = 0;

  //! False for a key-only sample, which is what a dispose notification is.
  bool validData = true;
  bool disposed = false;

  //! Config-assigned channel id, e.g. "GlobalPose". Keys the health row.
  std::string channelId;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_SAMPLEMETA_HPP_
