#include "aegis/umaa/UmaaTypeCatalog.hpp"

#include <utility>

#include "UMAA/MM/BaseType/TaskPlanType.hpp"
#include "UMAA/MM/ConditionalReport/ConditionalReportType.hpp"
#include "UMAA/MM/ObjectiveExecutionStatus/ObjectiveExecutionReportType.hpp"
#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "UMAA/SA/SpeedStatus/SpeedReportType.hpp"
#include "UMAA/SA/VelocityStatus/VelocityReportType.hpp"
#include "UMAA/SEM/SASConfig/SASConfigReportType.hpp"
#include "UMAA/SEM/SASStatus/SASStatusReportType.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/umaa/ConditionalReportRuntime.hpp"
#include "aegis/umaa/GlobalPoseDecoder.hpp"
#include "aegis/umaa/ObjectiveExecutionDecoder.hpp"
#include "aegis/umaa/ObjectivePool.hpp"
#include "aegis/umaa/SASConfigDecoder.hpp"
#include "aegis/umaa/SASStatusDecoder.hpp"
#include "aegis/umaa/SpeedDecoder.hpp"
#include "aegis/umaa/VelocityDecoder.hpp"

namespace aegis::umaa {

//! \brief One listening reader + health recorder + stateless decoder. Every
//! plain source-keyed report topic instantiates this; large-collection topics
//! get their own runtimes in later milestones.
template <class DataType, class Decoder>
class SimpleTopicRuntime : public ITopicRuntime {
 public:
  SimpleTopicRuntime(const config::TopicSpec& spec, const std::string& topicName, const ReaderContext& context)
      : health_(std::make_shared<health::TopicHealthRecorder>(spec.id, topicName, shortTypeName(spec.typeName),
                                                              spec.staleAfterS, spec.deadAfterS)),
        reader_(context.participant->participant(), context.participant->subscriber(), topicName, spec.id,
                spec.lateJoin ? dds::lateJoinReaderQos() : dds::monitorReaderQos(), health_, context.clock,
                context.dispatcher,
                [sink = context.sink, decoder = Decoder()](const DataType& sample, const core::SampleMeta& meta) {
                  decoder(sample, meta, sink.get());
                }) {
    context.healthRegistry->add(health_);
  }

  void start() override { reader_.start(); }
  void stop() override { reader_.stop(); }

 private:
  std::shared_ptr<health::TopicHealthRecorder> health_;
  dds::ListeningReader<DataType> reader_;
};

//! Like SimpleTopicRuntime but with an arbitrary handler -- for topics whose
//! samples feed mission-side machinery (tracker, pool) rather than the state
//! sink directly.
template <class DataType>
class CallbackTopicRuntime : public ITopicRuntime {
 public:
  using Handler = std::function<void(const DataType&, const core::SampleMeta&)>;

  CallbackTopicRuntime(const config::TopicSpec& spec, const std::string& topicName, const ReaderContext& context,
                       Handler handler)
      : health_(std::make_shared<health::TopicHealthRecorder>(spec.id, topicName, shortTypeName(spec.typeName),
                                                              spec.staleAfterS, spec.deadAfterS)),
        reader_(context.participant->participant(), context.participant->subscriber(), topicName, spec.id,
                spec.lateJoin ? dds::lateJoinReaderQos() : dds::monitorReaderQos(), health_, context.clock,
                context.dispatcher, std::move(handler)) {
    context.healthRegistry->add(health_);
  }

  void start() override { reader_.start(); }
  void stop() override { reader_.stop(); }

 private:
  std::shared_ptr<health::TopicHealthRecorder> health_;
  dds::ListeningReader<DataType> reader_;
};

bool isSupportedTopicType(const std::string& typeName) {
  return (typeName == ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic) ||
         (typeName == ::UMAA::SA::SpeedStatus::SpeedReportTypeTopic) ||
         (typeName == ::UMAA::SA::VelocityStatus::VelocityReportTypeTopic) ||
         (typeName == ::UMAA::SEM::SASStatus::SASStatusReportTypeTopic) ||
         (typeName == ::UMAA::SEM::SASConfig::SASConfigReportTypeTopic) ||
         (typeName == ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic) ||
         (typeName == ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportTypeTopic) ||
         (typeName == ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElementTopic);
}

std::string shortTypeName(const std::string& typeName) {
  const std::string::size_type separator = typeName.rfind("::");
  if (separator == std::string::npos) {
    return typeName;
  }
  return typeName.substr(separator + 2U);
}

std::unique_ptr<ITopicRuntime> createTopicRuntime(const config::TopicSpec& spec, const ReaderContext& context) {
  if (spec.typeName == ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic) {
    return std::make_unique<SimpleTopicRuntime<::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType, GlobalPoseDecoder>>(
        spec, ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic, context);
  }
  if (spec.typeName == ::UMAA::SA::SpeedStatus::SpeedReportTypeTopic) {
    return std::make_unique<SimpleTopicRuntime<::UMAA::SA::SpeedStatus::SpeedReportType, SpeedDecoder>>(
        spec, ::UMAA::SA::SpeedStatus::SpeedReportTypeTopic, context);
  }
  if (spec.typeName == ::UMAA::SA::VelocityStatus::VelocityReportTypeTopic) {
    return std::make_unique<SimpleTopicRuntime<::UMAA::SA::VelocityStatus::VelocityReportType, VelocityDecoder>>(
        spec, ::UMAA::SA::VelocityStatus::VelocityReportTypeTopic, context);
  }
  if (spec.typeName == ::UMAA::SEM::SASStatus::SASStatusReportTypeTopic) {
    return std::make_unique<SimpleTopicRuntime<::UMAA::SEM::SASStatus::SASStatusReportType, SASStatusDecoder>>(
        spec, ::UMAA::SEM::SASStatus::SASStatusReportTypeTopic, context);
  }
  if (spec.typeName == ::UMAA::SEM::SASConfig::SASConfigReportTypeTopic) {
    return std::make_unique<SimpleTopicRuntime<::UMAA::SEM::SASConfig::SASConfigReportType, SASConfigDecoder>>(
        spec, ::UMAA::SEM::SASConfig::SASConfigReportTypeTopic, context);
  }
  if (spec.typeName == ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic) {
    return std::make_unique<ConditionalReportRuntime>(spec, context);
  }
  if (spec.typeName == ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportTypeTopic) {
    ObjectiveTracker* tracker = context.objectiveTracker;
    return std::make_unique<CallbackTopicRuntime<::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType>>(
        spec, ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportTypeTopic, context,
        [tracker, decoder = ObjectiveExecutionDecoder()](
            const ::UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType& sample,
            const core::SampleMeta& meta) { decoder(sample, meta, tracker); });
  }
  if (spec.typeName == ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElementTopic) {
    ObjectivePool* pool = context.objectivePool;
    return std::make_unique<CallbackTopicRuntime<::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement>>(
        spec, ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElementTopic, context,
        [pool](const ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement& element, const core::SampleMeta& meta) {
          if (pool != nullptr) {
            pool->onSample(element, meta);
          }
        });
  }
  return nullptr;
}

}  // namespace aegis::umaa
