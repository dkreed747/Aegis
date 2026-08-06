#include "aegis/umaa/ObjectivePool.hpp"

#include "aegis/umaa/SpecializationRegistry.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

static std::string elementKeyText(const ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement& element) {
  return toGuid(element.setID()).toString() + "/" + toGuid(element.elementID()).toString();
}

ObjectivePool::ObjectivePool(SpecializationRegistry* registry) : registry_(registry) {}

void ObjectivePool::onSample(const ::UMAA::MM::BaseType::TaskPlanTypeObjectivesSetElement& element,
                             const core::SampleMeta& meta) {
  const std::string elementKey = elementKeyText(element);
  if (!meta.validData) {
    const auto it = elementKeyToObjectiveId_.find(elementKey);
    if (it != elementKeyToObjectiveId_.end()) {
      byObjectiveId_.erase(it->second);
      elementKeyToObjectiveId_.erase(it);
      ++version_;
    }
    return;
  }

  const ::UMAA::MM::BaseType::ObjectiveType& objective = element.element();
  ObjectiveMeta metaEntry;
  metaEntry.name = objective.name();
  metaEntry.specializationId = toGuid(objective.specializationID()).toString();
  metaEntry.specializationEpochNs = toEpochNanos(objective.specializationTimestamp());
  metaEntry.specializationTopic = objective.specializationTopic();

  // Indexed by objectiveID -- NOT elementID -- because the join arrives from
  // ObjectiveExecutionReport carrying objectiveID.
  const std::string objectiveId = toGuid(objective.objectiveID()).toString();
  byObjectiveId_[objectiveId] = metaEntry;
  elementKeyToObjectiveId_[elementKey] = objectiveId;
  ++version_;

  if (registry_ != nullptr) {
    registry_->requestSubscription(metaEntry.specializationTopic);
  }
}

const ObjectiveMeta* ObjectivePool::find(const std::string& objectiveId) const {
  const auto it = byObjectiveId_.find(objectiveId);
  return (it == byObjectiveId_.end()) ? nullptr : &it->second;
}

uint64_t ObjectivePool::version() const { return version_; }

std::size_t ObjectivePool::size() const { return byObjectiveId_.size(); }

}  // namespace aegis::umaa
