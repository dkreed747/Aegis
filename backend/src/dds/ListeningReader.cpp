#include "aegis/dds/ListeningReader.hpp"

namespace aegis::dds {

::dds::core::status::StatusMask monitorStatusMask() {
  return ::dds::core::status::StatusMask::data_available() |
         ::dds::core::status::StatusMask::subscription_matched() |
         ::dds::core::status::StatusMask::liveliness_changed() |
         ::dds::core::status::StatusMask::sample_lost() |
         ::dds::core::status::StatusMask::sample_rejected() |
         ::dds::core::status::StatusMask::requested_incompatible_qos() |
         ::dds::core::status::StatusMask::requested_deadline_missed();
}

}  // namespace aegis::dds
