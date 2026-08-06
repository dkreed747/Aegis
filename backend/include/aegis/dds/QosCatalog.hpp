#ifndef AEGIS_DDS_QOSCATALOG_HPP_
#define AEGIS_DDS_QOSCATALOG_HPP_

#include <cstdint>
#include <dds/dds.hpp>

namespace aegis::dds {

//! \brief Reader QoS for a passive monitor.
//!
//! A monitor must request the WEAKEST QoS it can tolerate. Requesting anything
//! stronger than a writer offers means the reader silently never matches, and
//! the tool then reports a perfectly healthy topic as dead -- the worst
//! possible failure for a diagnostic. Every choice here is deliberately
//! different from umaa-cpp's UMAA_Base_Profile:
//!
//!   RELIABILITY  RELIABLE, matching what UMAA writers offer.
//!   DURABILITY   VOLATILE. TRANSIENT_LOCAL would match ONLY TRANSIENT_LOCAL
//!                writers; slow topics opt back in via lateJoinReaderQos().
//!   HISTORY      KEEP_LAST 64, sized to absorb listener scheduling jitter at
//!                24 Hz rather than for a poll loop. sample_lost proves whether
//!                it is enough.
//!   DEADLINE     unset. Requesting one against writers that offer none is a
//!                requested-vs-offered incompatibility, so we would match
//!                nothing at all.
//!   DEST_ORDER   left at reception order. Source-timestamp ordering silently
//!                DROPS samples from a writer whose clock runs behind, and a
//!                monitor must show what actually arrived.
::dds::sub::qos::DataReaderQos monitorReaderQos();

//! \brief As above but TRANSIENT_LOCAL, for slow-changing topics where
//! late-join replay is what populates the panel at all: conditionals,
//! objectives, config reports, and large-collection element topics.
::dds::sub::qos::DataReaderQos lateJoinReaderQos();

//! \brief Writer QoS compatible with monitorReaderQos(), for tests and tools.
::dds::pub::qos::DataWriterQos compatibleWriterQos();

}  // namespace aegis::dds

#endif  // AEGIS_DDS_QOSCATALOG_HPP_
