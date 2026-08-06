#include "aegis/dds/DdsParticipant.hpp"

#include <org/eclipse/cyclonedds/core/DDScObjectDelegate.hpp>

namespace aegis::dds {

DdsParticipant::DdsParticipant(int32_t domainId)
    : domainId_(domainId), participant_(domainId), subscriber_(participant_) {}

DdsParticipant::DdsParticipant(
    int32_t domainId, const ::dds::domain::qos::DomainParticipantQos& qos)
    : domainId_(domainId),
      participant_(domainId, qos),
      subscriber_(participant_) {}

const ::dds::domain::DomainParticipant& DdsParticipant::participant() const {
  return participant_;
}

const ::dds::sub::Subscriber& DdsParticipant::subscriber() const {
  return subscriber_;
}

int32_t DdsParticipant::domainId() const { return domainId_; }

dds_entity_t DdsParticipant::nativeHandle() const {
  return participant_.delegate()->get_ddsc_entity();
}

}  // namespace aegis::dds
