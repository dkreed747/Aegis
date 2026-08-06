#include "aegis/umaa/ConditionalSetAssembler.hpp"

#include <map>

#include "LargeSet.h"
#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

using SetElement = ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement;
using ConditionalSet = ::arlcore::umaa::LargeSet<::UMAA::MM::Conditional::ConditionalType, SetElement>;

class ConditionalSetAssembler::Impl {
 public:
  ConditionalSet& setFor(const std::array<uint8_t, 16>& setId) {
    const std::string key = toGuid(setId).toString();
    auto it = sets_.find(key);
    if (it == sets_.end()) {
      it = sets_.emplace(key, ConditionalSet(::arlcore::NumericGuid(setId))).first;
    }
    return it->second;
  }

  std::map<std::string, ConditionalSet> sets_;
};

ConditionalSetAssembler::ConditionalSetAssembler() : impl_(new Impl()) {}

ConditionalSetAssembler::~ConditionalSetAssembler() = default;

void ConditionalSetAssembler::receiveElement(const SetElement& element) {
  impl_->setFor(element.setID()).receive(element);
}

void ConditionalSetAssembler::disposeElement(const SetElement& element) {
  impl_->setFor(element.setID()).dispose(element);
}

std::optional<std::vector<ConditionalRef>> ConditionalSetAssembler::applyReport(
    const ::UMAA::MM::ConditionalReport::ConditionalReportType& report) {
  ConditionalSet& set = impl_->setFor(report.conditionalsSetMetadata().setID());
  const ::arlcore::umaa::LargeSetResult<::UMAA::MM::Conditional::ConditionalType> result =
      set.receive(report.conditionalsSetMetadata());

  if (result.status == ::arlcore::umaa::LargeSetStatus::EMPTY_SET) {
    return std::vector<ConditionalRef>();
  }
  if (result.status != ::arlcore::umaa::LargeSetStatus::VALID_SET) {
    return std::nullopt;
  }
  const std::shared_ptr<const std::unordered_set<::UMAA::MM::Conditional::ConditionalType,
                                                 ::arlcore::umaa::ElementHasher<::UMAA::MM::Conditional::ConditionalType>>>
      elements = result.set.lock();
  if (elements == nullptr) {
    return std::nullopt;
  }

  std::vector<ConditionalRef> refs;
  refs.reserve(elements->size());
  for (const ::UMAA::MM::Conditional::ConditionalType& conditional : *elements) {
    ConditionalRef ref;
    ref.conditionalId = toGuid(conditional.conditionalID());
    ref.name = conditional.name();
    ref.specializationId = toGuid(conditional.specializationID());
    ref.specializationEpochNs = toEpochNanos(conditional.specializationTimestamp());
    ref.specializationTopic = conditional.specializationTopic();
    refs.push_back(std::move(ref));
  }
  return refs;
}

}  // namespace aegis::umaa
