#ifndef AEGIS_DDS_DDSPARTICIPANT_HPP_
#define AEGIS_DDS_DDSPARTICIPANT_HPP_

#include <cstdint>
#include <dds/dds.hpp>

namespace aegis::dds {

//! \brief Owns the single DomainParticipant and its monitor Subscriber.
//!
//! This is the ONLY file in Aegis that reaches into the ddscxx internal
//! delegate namespace, and it does so for one reason: nativeHandle().
//!
//! Bus-wide topic discovery needs the builtin DCPSPublication reader, and the
//! ddscxx dds/sub/discovery.hpp operations are documented "not yet
//! implemented", so that reader must be created through the C API. The
//! alternative to sharing this participant is creating a second, C-only
//! participant on the same domain
//! -- but a second participant is visible on the wire: extra SPDP traffic, an
//! extra lease every remote node maintains, and an extra row in everyone else's
//! DCPSParticipant table. A tool whose entire premise is passive observation
//! must not show up twice on a bus someone is debugging.
//!
//! The exposure is one call with a signature stable since ddscxx 0.7, declared
//! in an installed public header
//! (org/eclipse/cyclonedds/core/DDScObjectDelegate.hpp:48), contained here.
// TODO(aegis-#1): depends on the ddscxx internal delegate API; revisit if
// CycloneDDS-CXX ever exposes a supported native-handle accessor.
class DdsParticipant {
 public:
  explicit DdsParticipant(int32_t domainId);
  DdsParticipant(int32_t domainId,
                 const ::dds::domain::qos::DomainParticipantQos& qos);

  DdsParticipant(const DdsParticipant&) = delete;
  DdsParticipant& operator=(const DdsParticipant&) = delete;

  const ::dds::domain::DomainParticipant& participant() const;
  const ::dds::sub::Subscriber& subscriber() const;
  int32_t domainId() const;

  //! \brief The underlying ddsc entity, for the builtin-topic reader only.
  dds_entity_t nativeHandle() const;

 private:
  int32_t domainId_;
  ::dds::domain::DomainParticipant participant_ = ::dds::core::null;
  ::dds::sub::Subscriber subscriber_ = ::dds::core::null;
};

}  // namespace aegis::dds

#endif  // AEGIS_DDS_DDSPARTICIPANT_HPP_
