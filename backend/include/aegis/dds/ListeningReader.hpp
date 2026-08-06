#ifndef AEGIS_DDS_LISTENINGREADER_HPP_
#define AEGIS_DDS_LISTENINGREADER_HPP_

#include <atomic>
#include <cstddef>
#include <dds/dds.hpp>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "aegis/core/IDrainable.hpp"
#include "aegis/core/IMonotonicClock.hpp"
#include "aegis/core/IReaderEvents.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/dds/ReaderEventBridge.hpp"
#include "aegis/health/TopicHealthRecorder.hpp"

namespace aegis::dds {

//! \brief Status set Aegis subscribes to. Deliberately not StatusMask::all():
//! all() includes writer-side bits that cannot apply to a reader, and
//! TDataReader.hpp:1566 warns subscription_matched throws UnsupportedError
//! where connectivity information is unavailable. Enumerating what we need
//! means an unexpected throw is a bug rather than a surprise.
::dds::core::status::StatusMask monitorStatusMask();

//! \brief A DataReader driven by DDS listener callbacks rather than polling.
//!
//! Poll-based readers cannot answer the questions a monitor exists to answer:
//! which topics are live, how many writers each has, and when one goes away.
//! Those are listener and discovery facts, not sample facts.
//!
//! THREADING CONTRACT -- the callbacks do no DDS work at all.
//!
//! on_data_available is NOT a safe place to call take(). Cyclone invokes it
//! synchronously on whichever thread triggered it, while holding the reader's
//! object lock, and there are two such threads in normal operation:
//!   - the thread calling listener() at attach time, if samples are already
//!     pending;
//!   - a local writer's own thread, because same-process delivery runs
//!     inline (dds_write -> deliver_locally_allinsync ->
//!     dds_reader_data_available_cb).
//! Calling take() from there deadlocks against that object lock, and takes the
//! publishing thread down with it.
//!
//! So the callbacks only record status and signal; the DISPATCH THREAD calls
//! take() from drain(). That also means Cyclone's own reader history (KEEP_LAST
//! 64 by QoS) is the bounded buffer, and overflow is reported through
//! sample_lost -- DDS's native accounting rather than a second one of ours.
template <class DataType>
class ListeningReader : public core::IReaderEvents, public core::IDrainable {
 public:
  using SampleHandler = std::function<void(const DataType&, const core::SampleMeta&)>;

  ListeningReader(const ::dds::domain::DomainParticipant& participant, const ::dds::sub::Subscriber& subscriber,
                  const std::string& topicName, std::string channelId, const ::dds::sub::qos::DataReaderQos& readerQos,
                  std::shared_ptr<health::TopicHealthRecorder> health, std::shared_ptr<core::IMonotonicClock> clock,
                  core::SampleDispatcher* dispatcher, SampleHandler handler)
      : channelId_(std::move(channelId)),
        health_(std::move(health)),
        clock_(std::move(clock)),
        dispatcher_(dispatcher),
        handler_(std::move(handler)),
        bridge_(new ReaderEventBridge<DataType>(this)),
        topic_(participant, topicName),
        reader_(subscriber, topic_, readerQos) {}

  ~ListeningReader() override { stop(); }

  ListeningReader(const ListeningReader&) = delete;
  ListeningReader& operator=(const ListeningReader&) = delete;

  //! \brief Attaches the listener. Separate from the constructor on purpose:
  //! attaching in a constructor lets Cyclone call back into an object whose
  //! members declared after reader_ are not yet initialized.
  void start() {
    if (running_.exchange(true)) {
      return;
    }
    if (dispatcher_ != nullptr) {
      dispatcher_->registerDrainable(this);
    }
    reader_.listener(bridge_.get(), monitorStatusMask());
  }

  //! \brief Idempotent. Detaches the listener, then closes the reader.
  void stop() {
    if (!running_.exchange(false)) {
      return;
    }
    // Leave the dispatcher first, so it cannot be mid-drain on this object
    // while we tear the reader down underneath it.
    if (dispatcher_ != nullptr) {
      dispatcher_->unregisterDrainable(this);
    }
    if (reader_ != ::dds::core::null) {
      reader_.listener(nullptr, ::dds::core::status::StatusMask::none());
      reader_.close();
    }
  }

  const std::string& channelId() const { return channelId_; }
  const std::string& topicName() const { return topic_.name(); }

  //! \brief Dispatch thread only. Takes from the reader and decodes.
  std::size_t drain() override {
    if (!running_.load(std::memory_order_acquire)) {
      return 0U;
    }
    if (!pending_.exchange(false, std::memory_order_acq_rel)) {
      return 0U;
    }

    const uint64_t nowNs = clock_->nowNanos();
    std::size_t validCount = 0U;
    std::size_t keyOnlyCount = 0U;

    try {
      ::dds::sub::LoanedSamples<DataType> samples = reader_.take();
      for (auto it = samples.begin(); it != samples.end(); ++it) {
        core::SampleMeta meta;
        meta.receptionMonotonicNs = nowNs;
        meta.channelId = channelId_;
        meta.validData = it->info().valid();
        meta.disposed = (it->info().state().instance_state() != ::dds::sub::status::InstanceState::alive());
        if (meta.validData) {
          ++validCount;
          if (handler_) {
            handler_(it->data(), meta);
          }
        } else {
          ++keyOnlyCount;
          if (handler_) {
            // Key-only sample (dispose/unregister): Cyclone still deserializes
            // the @key fields, and handlers route removals by them --
            // set-element eviction, specialization retirement, objective
            // cleanup all depend on this being the real sample, not a
            // default-constructed one.
            handler_(it->data(), meta);
          }
        }
      }
    } catch (const ::dds::core::Exception&) {
      // drain() can race stop(): take() on a closed entity throws
      // AlreadyClosedError. Account for it rather than letting it escape.
      health_->recordReadError();
      return 0U;
    }

    if ((validCount + keyOnlyCount) > 0U) {
      health_->recordReceived(validCount, keyOnlyCount, 0U, nowNs, 0);
    }
    return validCount + keyOnlyCount;
  }

  //! \brief Cyclone thread, holding the reader's object lock. Signal only --
  //! see the threading contract above.
  void onDataAvailable() override {
    pending_.store(true, std::memory_order_release);
    if (dispatcher_ != nullptr) {
      dispatcher_->signal();
    }
  }

  void onSubscriptionMatched(const core::MatchEvent& event) override { health_->onSubscriptionMatched(event); }
  void onLivelinessChanged(const core::LivelinessEvent& event) override { health_->onLivelinessChanged(event); }
  void onSampleLost(int32_t totalCount) override { health_->onSampleLost(totalCount); }
  void onSampleRejected(int32_t totalCount, int32_t reasonId) override {
    health_->onSampleRejected(totalCount, reasonId);
  }
  void onRequestedIncompatibleQos(int32_t totalCount, int32_t lastPolicyId) override {
    health_->onRequestedIncompatibleQos(totalCount, lastPolicyId);
  }
  void onRequestedDeadlineMissed(int32_t totalCount) override { health_->onRequestedDeadlineMissed(totalCount); }

 private:
  std::string channelId_;
  std::shared_ptr<health::TopicHealthRecorder> health_;
  std::shared_ptr<core::IMonotonicClock> clock_;
  core::SampleDispatcher* dispatcher_;
  SampleHandler handler_;
  std::atomic<bool> running_{false};
  std::atomic<bool> pending_{false};

  // Declaration order IS teardown order under reverse destruction: the reader
  // is destroyed before the bridge it points at, never the other way round.
  std::unique_ptr<ReaderEventBridge<DataType>> bridge_;
  ::dds::topic::Topic<DataType> topic_;
  ::dds::sub::DataReader<DataType> reader_;
};

}  // namespace aegis::dds

#endif  // AEGIS_DDS_LISTENINGREADER_HPP_
