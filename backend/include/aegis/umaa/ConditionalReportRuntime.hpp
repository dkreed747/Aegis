#ifndef AEGIS_UMAA_CONDITIONALREPORTRUNTIME_HPP_
#define AEGIS_UMAA_CONDITIONALREPORTRUNTIME_HPP_

#include <memory>
#include <string>

#include "UMAA/MM/ConditionalReport/ConditionalReportType.hpp"
#include "aegis/config/AegisConfig.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/umaa/ConditionalSetAssembler.hpp"
#include "aegis/umaa/ITopicRuntime.hpp"
#include "aegis/umaa/MissionComposer.hpp"
#include "aegis/umaa/SpecializationRegistry.hpp"

namespace aegis::umaa {

struct ReaderContext;

//! \brief The ConditionalReport pipeline: the source-keyed report reader plus
//! its set-element companion, feeding the LargeSet assembler. A VALID set
//! hands the composer its conditional refs and asks the registry to
//! subscribe to every specializationTopic it names -- which is the moment a
//! specialization becomes a runtime discovery rather than a config entry.
class ConditionalReportRuntime : public ITopicRuntime {
 public:
  ConditionalReportRuntime(const config::TopicSpec& spec, const ReaderContext& context);

  void start() override;
  void stop() override;

 private:
  std::shared_ptr<health::TopicHealthRecorder> reportHealth_;
  std::shared_ptr<health::TopicHealthRecorder> elementHealth_;
  std::shared_ptr<ConditionalSetAssembler> assembler_;
  std::unique_ptr<dds::ListeningReader<::UMAA::MM::ConditionalReport::ConditionalReportType>> reportReader_;
  std::unique_ptr<
      dds::ListeningReader<::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement>>
      elementReader_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_CONDITIONALREPORTRUNTIME_HPP_
