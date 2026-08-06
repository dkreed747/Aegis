#ifndef AEGIS_UMAA_WATERZONEHANDLER_HPP_
#define AEGIS_UMAA_WATERZONEHANDLER_HPP_

#include <memory>
#include <string>

#include "UMAA/MM/Conditional/WaterZoneConditionalType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/umaa/ISpecializationHandler.hpp"

namespace aegis::umaa {

//! \brief WaterZoneConditionalType -> RenderableFeature fragments.
//!
//! The zone is a VECTOR of shapes (up to 16), each polygon or ellipse; a
//! single-polygon model would be wrong on the first real multi-shape zone.
//! The specialization carries no name -- the display label joins from
//! ConditionalType.name at composition time.
class WaterZoneHandler : public ISpecializationHandler {
 public:
  const std::string& specializationTopic() const override;
  void createReaders(const SpecializationContext& context) override;
  void stop() override;

  //! \brief Public and DDS-free so decode is unit-testable: key-only samples
  //! retire the index entry, valid ones upsert the decoded fragment.
  static void onSample(const ::UMAA::MM::Conditional::WaterZoneConditionalType& sample, const core::SampleMeta& meta,
                       SpecializationIndex* index);

 private:
  std::shared_ptr<health::TopicHealthRecorder> health_;
  std::unique_ptr<dds::ListeningReader<::UMAA::MM::Conditional::WaterZoneConditionalType>> reader_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_WATERZONEHANDLER_HPP_
