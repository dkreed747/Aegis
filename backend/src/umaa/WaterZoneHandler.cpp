#include "aegis/umaa/WaterZoneHandler.hpp"

#include <utility>

#include "aegis/dds/QosCatalog.hpp"
#include "aegis/umaa/ElevationDecoder.hpp"
#include "aegis/umaa/ShapeDecoder.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"

using ZoneKind = UMAA::Common::MaritimeEnumeration::WaterZoneKindEnumModule::WaterZoneKindEnumType;

namespace aegis::umaa {

const std::string& WaterZoneHandler::specializationTopic() const {
  return ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic;
}

void WaterZoneHandler::createReaders(const SpecializationContext& context) {
  health_ = std::make_shared<health::TopicHealthRecorder>("WaterZoneConditional", specializationTopic(),
                                                          "WaterZoneConditionalType", context.staleAfterS,
                                                          context.staleAfterS * 2.0);
  context.healthRegistry->add(health_);
  SpecializationIndex* index = context.index;
  reader_ = std::make_unique<dds::ListeningReader<::UMAA::MM::Conditional::WaterZoneConditionalType>>(
      context.participant->participant(), context.participant->subscriber(), specializationTopic(),
      "WaterZoneConditional", dds::lateJoinReaderQos(), health_, context.clock, context.dispatcher,
      [index](const ::UMAA::MM::Conditional::WaterZoneConditionalType& sample, const core::SampleMeta& meta) {
        onSample(sample, meta, index);
      });
  reader_->start();
}

void WaterZoneHandler::stop() {
  if (reader_ != nullptr) {
    reader_->stop();
  }
}

void WaterZoneHandler::onSample(const ::UMAA::MM::Conditional::WaterZoneConditionalType& sample,
                                const core::SampleMeta& meta, SpecializationIndex* index) {
  if (index == nullptr) {
    return;
  }
  const std::string referenceId = toGuid(sample.specializationReferenceID()).toString();
  if (!meta.validData) {
    // Dispose: the zone was retracted; the key field survives per the
    // ListeningReader contract.
    index->remove(referenceId);
    return;
  }

  DecodedSpecialization spec;
  spec.referenceEpochNs = toEpochNanos(sample.specializationReferenceTimestamp());
  spec.receptionMonotonicNs = meta.receptionMonotonicNs;

  state::RenderableFeature& fragment = spec.fragment;
  fragment.id = referenceId;
  fragment.kindId = "conditional";
  fragment.specializationTopic = ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic;
  fragment.decoded = true;
  const bool keepIn = sample.zoneKind() == ZoneKind::INSIDE;
  fragment.styleHint = keepIn ? "keepIn" : "keepOut";
  for (const ::UMAA::MM::BaseType::ShapeVariantType& shape : sample.zone()) {
    std::optional<state::FeatureShape> decoded = decodeShape(shape);
    if (decoded.has_value()) {
      fragment.shapes.push_back(std::move(decoded.value()));
    }
  }
  fragment.ceiling = decodeElevation(sample.ceiling());
  fragment.floor = decodeElevation(sample.floor());
  fragment.details.push_back({"zoneKind", keepIn ? "KEEP-IN" : "KEEP-OUT"});
  fragment.details.push_back({"shapes", std::to_string(fragment.shapes.size())});

  index->upsert(referenceId, std::move(spec));
}

}  // namespace aegis::umaa
