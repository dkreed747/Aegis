#include "aegis/umaa/SpecializationRegistry.hpp"

#include <utility>

namespace aegis::umaa {

SpecializationRegistry::SpecializationRegistry(SpecializationContext context, bool autoSubscribe)
    : context_(std::move(context)), autoSubscribe_(autoSubscribe) {}

void SpecializationRegistry::registerHandler(std::unique_ptr<ISpecializationHandler> handler) {
  const std::string topic = handler->specializationTopic();
  handlers_[topic] = std::move(handler);
}

void SpecializationRegistry::requestSubscription(const std::string& topic) {
  if (!requested_.insert(topic).second) {
    return;
  }
  {
    std::scoped_lock lock(seenMutex_);
    seen_.insert(topic);
  }
  if (!autoSubscribe_) {
    return;
  }
  if (handlers_.count(topic) > 0U) {
    pending_.push_back(topic);
  }
}

void SpecializationRegistry::processPending() {
  for (const std::string& topic : pending_) {
    if (activated_.count(topic) > 0U) {
      continue;
    }
    handlers_[topic]->createReaders(context_);
    activated_.insert(topic);
  }
  pending_.clear();
}

void SpecializationRegistry::stopAll() {
  for (auto& entry : handlers_) {
    entry.second->stop();
  }
}

std::vector<std::string> SpecializationRegistry::registeredTopics() const {
  std::vector<std::string> topics;
  topics.reserve(handlers_.size());
  for (const auto& entry : handlers_) {
    topics.push_back(entry.first);
  }
  return topics;
}

std::vector<std::string> SpecializationRegistry::seenTopics() const {
  std::scoped_lock lock(seenMutex_);
  return std::vector<std::string>(seen_.begin(), seen_.end());
}

bool SpecializationRegistry::isActivated(const std::string& topic) const { return activated_.count(topic) > 0U; }

}  // namespace aegis::umaa
