#ifndef AEGIS_HEALTH_TOPICHEALTHRECORDER_HPP_
#define AEGIS_HEALTH_TOPICHEALTHRECORDER_HPP_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "aegis/core/IReaderEvents.hpp"
#include "aegis/core/Types.hpp"
#include "aegis/health/TopicHealthRecord.hpp"

namespace aegis::health {

//! \brief Accumulates one topic's health from reader callbacks.
//!
//! Counters are accumulated here rather than polled from the reader, and that
//! is not a style preference. ddscxx resets a communication status to FALSE
//! before invoking the listener for it (TDataReader.hpp:1549-1554), so once a
//! status bit is in the listener mask, a later reader_.sample_lost_status()
//! read returns an already-consumed value and every *_change field is zero.
//! umaa-cpp's getHealthInfo() polls exactly those, which is why Aegis does not
//! reuse it.
//!
//! Every method here is called on the Cyclone receive thread and does only
//! relaxed atomic updates -- no allocation, no lock, no logging.
class TopicHealthRecorder : public core::IReaderEvents {
 public:
  TopicHealthRecorder(std::string channelId, std::string topicName,
                      std::string typeName, core::flt64_t staleAfterS,
                      core::flt64_t deadAfterS);

  void onDataAvailable() override;
  void onSubscriptionMatched(const core::MatchEvent& event) override;
  void onLivelinessChanged(const core::LivelinessEvent& event) override;
  void onSampleLost(int32_t totalCount) override;
  void onSampleRejected(int32_t totalCount, int32_t reasonId) override;
  void onRequestedIncompatibleQos(int32_t totalCount,
                                  int32_t lastPolicyId) override;
  void onRequestedDeadlineMissed(int32_t totalCount) override;

  //! \brief Called from the listener thread after a successful take().
  void recordReceived(std::size_t sampleCount, std::size_t keyOnlyCount,
                      std::size_t droppedCount, uint64_t receptionMonotonicNs,
                      int64_t sourceEpochNs);
  void recordReadError();

  //! \brief Builds an immutable copy. Dispatch thread only.
  TopicHealthRecord snapshot(uint64_t nowMonotonicNs,
                             int32_t discoveredWriterCount) const;

  const std::string& channelId() const;
  void markUnsupportedType();

 private:
  std::string channelId_;
  std::string topicName_;
  std::string typeName_;
  core::flt64_t staleAfterS_;
  core::flt64_t deadAfterS_;

  std::atomic<bool> unsupportedType_{false};
  std::atomic<bool> everReceived_{false};
  std::atomic<uint64_t> lastSampleMonotonicNs_{0U};
  std::atomic<int64_t> lastSampleSourceEpochNs_{0};
  std::atomic<int64_t> lastClockSkewNs_{0};

  std::atomic<uint64_t> sampleCount_{0U};
  std::atomic<uint64_t> keyOnlySampleCount_{0U};
  std::atomic<uint64_t> droppedByQueueCount_{0U};
  std::atomic<uint64_t> readErrorCount_{0U};

  std::atomic<int32_t> matchedWriterCount_{0};
  std::atomic<int32_t> totalMatchCount_{0};
  std::atomic<int32_t> aliveWriterCount_{0};
  std::atomic<int32_t> notAliveWriterCount_{0};

  std::atomic<int32_t> sampleLostCount_{0};
  std::atomic<int32_t> sampleRejectedCount_{0};
  std::atomic<int32_t> lastSampleRejectedReason_{0};
  std::atomic<int32_t> incompatibleQosCount_{0};
  std::atomic<int32_t> lastIncompatibleQosPolicyId_{-1};
  std::atomic<int32_t> deadlineMissedCount_{0};

  mutable std::mutex writersMutex_;
  std::vector<WriterIdentity> writers_;
};

}  // namespace aegis::health

#endif  // AEGIS_HEALTH_TOPICHEALTHRECORDER_HPP_
