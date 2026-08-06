#include "aegis/dds/QosCatalog.hpp"

static const int32_t kMonitorHistoryDepth = 64;
static const int32_t kLateJoinHistoryDepth = 256;

namespace aegis::dds {

::dds::sub::qos::DataReaderQos monitorReaderQos() {
  ::dds::sub::qos::DataReaderQos qos;
  qos << ::dds::core::policy::Reliability::Reliable()
      << ::dds::core::policy::Durability::Volatile()
      << ::dds::core::policy::History::KeepLast(kMonitorHistoryDepth);
  return qos;
}

::dds::sub::qos::DataReaderQos lateJoinReaderQos() {
  ::dds::sub::qos::DataReaderQos qos;
  qos << ::dds::core::policy::Reliability::Reliable()
      << ::dds::core::policy::Durability::TransientLocal()
      << ::dds::core::policy::History::KeepLast(kLateJoinHistoryDepth);
  return qos;
}

::dds::pub::qos::DataWriterQos compatibleWriterQos() {
  ::dds::pub::qos::DataWriterQos qos;
  qos << ::dds::core::policy::Reliability::Reliable()
      << ::dds::core::policy::Durability::TransientLocal()
      << ::dds::core::policy::History::KeepLast(kMonitorHistoryDepth);
  return qos;
}

}  // namespace aegis::dds
