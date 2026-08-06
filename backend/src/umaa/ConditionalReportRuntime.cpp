#include "aegis/umaa/ConditionalReportRuntime.hpp"

#include <utility>
#include <vector>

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
  registry_ = context.specializationRegistry;
  composer_ = context.missionComposer;

  std::shared_ptr<ConditionalSetAssembler> assembler = assembler_;
  ConditionalReportRuntime* self = this;
  elementReader_ = std::make_unique<dds::ListeningReader<ElementType>>(
      context.participant->participant(), context.participant->subscriber(),
      ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic, elementId,
      dds::lateJoinReaderQos(), elementHealth_, context.clock, context.dispatcher,
      [assembler, self](const ElementType& element, const core::SampleMeta& meta) {
        if (meta.validData) {
          assembler->receiveElement(element);
        } else {
          assembler->disposeElement(element);
        }
        // The element that just landed may be the one that completes a report
        // we could not assemble earlier.
        self->retryPendingReports();
      });

  reportReader_ = std::make_unique<dds::ListeningReader<ReportType>>(
      context.participant->participant(), context.participant->subscriber(),
      ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic, spec.id, reportQos, reportHealth_, context.clock,
      context.dispatcher, [self](const ReportType& report, const core::SampleMeta& meta) {
        if (!meta.validData) {
          return;
        }
        self->applyAndPublish(report);
      });
}

void ConditionalReportRuntime::applyAndPublish(const ReportType& report) {
  const core::Guid setId = toGuid(report.conditionalsSetMetadata().setID());
  std::optional<std::vector<ConditionalRef>> refs = assembler_->applyReport(report);
  if (!refs.has_value()) {
    // Set not assembled yet. Retain the report rather than drop it: a publisher
    // that sends its conditionals once at startup never repeats them, so
    // returning here used to lose the whole set permanently whenever the report
    // won the race against its elements (aegis-#11).
    pendingReports_[setId] = report;
    return;
  }
  pendingReports_.erase(setId);
  if (registry_ != nullptr) {
    for (const ConditionalRef& ref : refs.value()) {
      registry_->requestSubscription(ref.specializationTopic);
    }
  }
  if (composer_ != nullptr) {
    composer_->updateConditionals(vehicleFromSource(report.source()), std::move(refs.value()));
  }
}

void ConditionalReportRuntime::retryPendingReports() {
  if (pendingReports_.empty()) {
    return;
  }
  // Copy first: applyAndPublish mutates pendingReports_, which would otherwise
  // invalidate the iteration.
  std::vector<ReportType> retryable;
  retryable.reserve(pendingReports_.size());
  for (const auto& entry : pendingReports_) {
    retryable.push_back(entry.second);
  }
  for (const ReportType& report : retryable) {
    applyAndPublish(report);
  }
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
