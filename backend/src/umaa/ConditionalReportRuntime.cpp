#include "aegis/umaa/ConditionalReportRuntime.hpp"

#include <utility>

#include "aegis/dds/QosCatalog.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"
#include "aegis/umaa/UmaaTypeCatalog.hpp"

using ReportType = UMAA::MM::ConditionalReport::ConditionalReportType;
using ElementType = UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement;

namespace aegis::umaa {

ConditionalReportRuntime::ConditionalReportRuntime(const config::TopicSpec& spec, const ReaderContext& context)
    : assembler_(std::make_shared<ConditionalSetAssembler>()) {
  std::string elementId = spec.id + "Conditionals";
  core::flt64_t elementStaleS = spec.staleAfterS;
  core::flt64_t elementDeadS = spec.deadAfterS;
  if (!spec.companions.empty()) {
    elementId = spec.companions.front().id;
  }

  reportHealth_ =
      std::make_shared<health::TopicHealthRecorder>(spec.id, ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic,
                                                    "ConditionalReportType", spec.staleAfterS, spec.deadAfterS);
  context.healthRegistry->add(reportHealth_);
  elementHealth_ = std::make_shared<health::TopicHealthRecorder>(
      elementId, ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic,
      "ConditionalReportTypeConditionalsSetElement", elementStaleS, elementDeadS);
  context.healthRegistry->add(elementHealth_);

  const ::dds::sub::qos::DataReaderQos reportQos = spec.lateJoin ? dds::lateJoinReaderQos() : dds::monitorReaderQos();

  // Element-before-report is the normal case under TRANSIENT_LOCAL, so the
  // element reader always late-joins regardless of the report's setting.
  std::shared_ptr<ConditionalSetAssembler> assembler = assembler_;
  elementReader_ = std::make_unique<dds::ListeningReader<ElementType>>(
      context.participant->participant(), context.participant->subscriber(),
      ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic, elementId,
      dds::lateJoinReaderQos(), elementHealth_, context.clock, context.dispatcher,
      [assembler](const ElementType& element, const core::SampleMeta& meta) {
        if (meta.validData) {
          assembler->receiveElement(element);
        } else {
          assembler->disposeElement(element);
        }
      });

  SpecializationRegistry* registry = context.specializationRegistry;
  MissionComposer* composer = context.missionComposer;
  reportReader_ = std::make_unique<dds::ListeningReader<ReportType>>(
      context.participant->participant(), context.participant->subscriber(),
      ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic, spec.id, reportQos, reportHealth_, context.clock,
      context.dispatcher, [assembler, registry, composer](const ReportType& report, const core::SampleMeta& meta) {
        if (!meta.validData) {
          return;
        }
        std::optional<std::vector<ConditionalRef>> refs = assembler->applyReport(report);
        if (!refs.has_value()) {
          // Set not assembled yet (elements in flight): keep last-good.
          return;
        }
        if (registry != nullptr) {
          for (const ConditionalRef& ref : refs.value()) {
            registry->requestSubscription(ref.specializationTopic);
          }
        }
        if (composer != nullptr) {
          composer->updateConditionals(vehicleFromServiceSource(report.source()), std::move(refs.value()));
        }
      });
}

void ConditionalReportRuntime::start() {
  elementReader_->start();
  reportReader_->start();
}

void ConditionalReportRuntime::stop() {
  if (reportReader_ != nullptr) {
    reportReader_->stop();
  }
  if (elementReader_ != nullptr) {
    elementReader_->stop();
  }
}

}  // namespace aegis::umaa
