#include "aegis/health/TopicHealthRecorder.hpp"

#include <utility>

#include "aegis/health/FreshnessPolicy.hpp"

namespace aegis::health {

TopicHealthRecorder::TopicHealthRecorder(std::string channelId,
                                         std::string topicName,
                                         std::string typeName,
                                         core::flt64_t staleAfterS,
                                         core::flt64_t deadAfterS)
    : channelId_(std::move(channelId)),
      topicName_(std::move(topicName)),
      typeName_(std::move(typeName)),
      staleAfterS_(staleAfterS),
      deadAfterS_(deadAfterS) {}

void TopicHealthRecorder::onDataAvailable() {
  // Sample accounting happens in recordReceived once take() has reported how
  // many samples actually arrived; this callback carries no count.
}

void TopicHealthRecorder::onSubscriptionMatched(const core::MatchEvent& event) {
  matchedWriterCount_.store(event.currentCount, std::memory_order_relaxed);
  totalMatchCount_.store(event.totalCount, std::memory_order_relaxed);
}

void TopicHealthRecorder::onLivelinessChanged(
    const core::LivelinessEvent& event) {
  aliveWriterCount_.store(event.aliveCount, std::memory_order_relaxed);
  notAliveWriterCount_.store(event.notAliveCount, std::memory_order_relaxed);
}

void TopicHealthRecorder::onSampleLost(int32_t totalCount) {
  sampleLostCount_.store(totalCount, std::memory_order_relaxed);
}

void TopicHealthRecorder::onSampleRejected(int32_t totalCount,
                                           int32_t reasonId) {
  sampleRejectedCount_.store(totalCount, std::memory_order_relaxed);
  lastSampleRejectedReason_.store(reasonId, std::memory_order_relaxed);
}

void TopicHealthRecorder::onRequestedIncompatibleQos(int32_t totalCount,
                                                     int32_t lastPolicyId) {
  incompatibleQosCount_.store(totalCount, std::memory_order_relaxed);
  lastIncompatibleQosPolicyId_.store(lastPolicyId, std::memory_order_relaxed);
}

void TopicHealthRecorder::onRequestedDeadlineMissed(int32_t totalCount) {
  deadlineMissedCount_.store(totalCount, std::memory_order_relaxed);
}

void TopicHealthRecorder::recordReceived(std::size_t sampleCount,
                                         std::size_t keyOnlyCount,
                                         std::size_t droppedCount,
                                         uint64_t receptionMonotonicNs,
                                         int64_t sourceEpochNs) {
  if (sampleCount > 0U) {
    sampleCount_.fetch_add(static_cast<uint64_t>(sampleCount),
                           std::memory_order_relaxed);
    lastSampleMonotonicNs_.store(receptionMonotonicNs,
                                 std::memory_order_relaxed);
    everReceived_.store(true, std::memory_order_release);
    if (sourceEpochNs != 0) {
      lastSampleSourceEpochNs_.store(sourceEpochNs, std::memory_order_relaxed);
    }
  }
  if (keyOnlyCount > 0U) {
    keyOnlySampleCount_.fetch_add(static_cast<uint64_t>(keyOnlyCount),
                                  std::memory_order_relaxed);
  }
  if (droppedCount > 0U) {
    droppedByQueueCount_.fetch_add(static_cast<uint64_t>(droppedCount),
                                   std::memory_order_relaxed);
  }
}

void TopicHealthRecorder::recordReadError() {
  readErrorCount_.fetch_add(1U, std::memory_order_relaxed);
}

void TopicHealthRecorder::markUnsupportedType() {
  unsupportedType_.store(true, std::memory_order_relaxed);
}

const std::string& TopicHealthRecorder::channelId() const { return channelId_; }

TopicHealthRecord TopicHealthRecorder::snapshot(
    uint64_t nowMonotonicNs, int32_t discoveredWriterCount) const {
  TopicHealthRecord record;
  record.channelId = channelId_;
  record.topicName = topicName_;
  record.typeName = typeName_;
  record.configured = true;
  record.staleAfterS = staleAfterS_;
  record.deadAfterS = deadAfterS_;

  if (everReceived_.load(std::memory_order_acquire)) {
    record.lastSampleMonotonicNs =
        lastSampleMonotonicNs_.load(std::memory_order_relaxed);
    const int64_t sourceEpoch =
        lastSampleSourceEpochNs_.load(std::memory_order_relaxed);
    if (sourceEpoch != 0) {
      record.lastSampleSourceEpochNs = sourceEpoch;
    }
  }
  record.lastClockSkewNs = lastClockSkewNs_.load(std::memory_order_relaxed);

  record.sampleCount = sampleCount_.load(std::memory_order_relaxed);
  record.keyOnlySampleCount =
      keyOnlySampleCount_.load(std::memory_order_relaxed);
  record.droppedByQueueCount =
      droppedByQueueCount_.load(std::memory_order_relaxed);
  record.readErrorCount = readErrorCount_.load(std::memory_order_relaxed);

  record.matchedWriterCount =
      matchedWriterCount_.load(std::memory_order_relaxed);
  record.totalMatchCount = totalMatchCount_.load(std::memory_order_relaxed);
  record.aliveWriterCount = aliveWriterCount_.load(std::memory_order_relaxed);
  record.notAliveWriterCount =
      notAliveWriterCount_.load(std::memory_order_relaxed);

  record.sampleLostCount = sampleLostCount_.load(std::memory_order_relaxed);
  record.sampleRejectedCount =
      sampleRejectedCount_.load(std::memory_order_relaxed);
  record.lastSampleRejectedReason =
      lastSampleRejectedReason_.load(std::memory_order_relaxed);
  record.incompatibleQosCount =
      incompatibleQosCount_.load(std::memory_order_relaxed);
  record.lastIncompatibleQosPolicyId =
      lastIncompatibleQosPolicyId_.load(std::memory_order_relaxed);
  record.deadlineMissedCount =
      deadlineMissedCount_.load(std::memory_order_relaxed);

  {
    std::scoped_lock lock(writersMutex_);
    record.writers = writers_;
  }

  if (unsupportedType_.load(std::memory_order_relaxed)) {
    record.liveness = TopicLiveness::UNSUPPORTED_TYPE;
  }
  record.liveness =
      evaluateLiveness(record, nowMonotonicNs, discoveredWriterCount);
  return record;
}

}  // namespace aegis::health
