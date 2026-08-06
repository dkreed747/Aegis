#ifndef AEGIS_DDS_READEREVENTBRIDGE_HPP_
#define AEGIS_DDS_READEREVENTBRIDGE_HPP_

#include <dds/dds.hpp>

#include "aegis/core/IReaderEvents.hpp"

namespace aegis::dds {

//! \brief The only class in Aegis that names dds::sub::DataReaderListener.
//!
//! Pure forwarding, and it must stay that way -- every method here runs on the
//! Cyclone receive thread. Derives from NoOpDataReaderListener rather than
//! DataReaderListener so unmasked statuses need no empty overrides.
//!
//! This indirection exists because CLAUDE.md bans `friend`, so the listener
//! cannot reach into the reader's privates. The resulting non-template,
//! DDS-free IReaderEvents seam turns out to be the better design anyway: it is
//! what makes the health model unit-testable with no DDS at all.
template <class DataType>
class ReaderEventBridge : public ::dds::sub::NoOpDataReaderListener<DataType> {
 public:
  explicit ReaderEventBridge(core::IReaderEvents* events) : events_(events) {}

  void on_data_available(::dds::sub::DataReader<DataType>& reader) override {
    static_cast<void>(reader);
    events_->onDataAvailable();
  }

  void on_subscription_matched(::dds::sub::DataReader<DataType>& reader,
                               const ::dds::core::status::SubscriptionMatchedStatus& status) override {
    static_cast<void>(reader);
    core::MatchEvent event;
    event.currentCount = status.current_count();
    event.totalCount = status.total_count();
    event.lastWriterHandle = 0U;
    events_->onSubscriptionMatched(event);
  }

  void on_liveliness_changed(::dds::sub::DataReader<DataType>& reader,
                             const ::dds::core::status::LivelinessChangedStatus& status) override {
    static_cast<void>(reader);
    core::LivelinessEvent event;
    event.aliveCount = status.alive_count();
    event.notAliveCount = status.not_alive_count();
    event.lastWriterHandle = 0U;
    events_->onLivelinessChanged(event);
  }

  void on_sample_lost(::dds::sub::DataReader<DataType>& reader,
                      const ::dds::core::status::SampleLostStatus& status) override {
    static_cast<void>(reader);
    events_->onSampleLost(status.total_count());
  }

  void on_sample_rejected(::dds::sub::DataReader<DataType>& reader,
                          const ::dds::core::status::SampleRejectedStatus& status) override {
    static_cast<void>(reader);
    events_->onSampleRejected(status.total_count(), 0);
  }

  void on_requested_incompatible_qos(::dds::sub::DataReader<DataType>& reader,
                                     const ::dds::core::status::RequestedIncompatibleQosStatus& status) override {
    static_cast<void>(reader);
    events_->onRequestedIncompatibleQos(status.total_count(), static_cast<int32_t>(status.last_policy_id()));
  }

  void on_requested_deadline_missed(::dds::sub::DataReader<DataType>& reader,
                                    const ::dds::core::status::RequestedDeadlineMissedStatus& status) override {
    static_cast<void>(reader);
    events_->onRequestedDeadlineMissed(status.total_count());
  }

 private:
  core::IReaderEvents* events_;
};

}  // namespace aegis::dds

#endif  // AEGIS_DDS_READEREVENTBRIDGE_HPP_
