#ifndef AEGIS_UMAA_CIRCLEOBJECTIVEHANDLER_HPP_
#define AEGIS_UMAA_CIRCLEOBJECTIVEHANDLER_HPP_

#include <memory>
#include <string>

#include "UMAA/MM/BaseType/CircleObjectiveType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/umaa/ISpecializationHandler.hpp"

namespace aegis::umaa {

//! \brief CircleObjectiveType -> a circular loiter feature.
//!
//! The THIRD registered specialization, added as the extension-point proof:
//! this file pair, one registerHandler line, one CMake source line and sim
//! data are the entire backend diff. The frontend needed NOTHING -- the
//! default renderer already draws the normalized ellipse.
class CircleObjectiveHandler : public ISpecializationHandler {
 public:
  const std::string& specializationTopic() const override;
  void createReaders(const SpecializationContext& context) override;
  void stop() override;

  //! \brief DDS-free decode seam for unit tests.
  static void onSample(const ::UMAA::MM::BaseType::CircleObjectiveType& sample, const core::SampleMeta& meta,
                       SpecializationIndex* index);

 private:
  std::shared_ptr<health::TopicHealthRecorder> health_;
  std::unique_ptr<dds::ListeningReader<::UMAA::MM::BaseType::CircleObjectiveType>> reader_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_CIRCLEOBJECTIVEHANDLER_HPP_
