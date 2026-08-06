#include "aegis/dds/BuiltinDiscoveryReader.hpp"

#include <cstring>
#include <string>

#include "aegis/core/Guid.hpp"

static const int32_t kTakeBatch = 16;

static std::string guidText(const dds_guid_t& guid) {
  aegis::core::Guid::Bytes bytes{};
  static_assert(sizeof(guid.v) == 16U, "dds_guid_t is 16 bytes");
  std::memcpy(bytes.data(), guid.v, bytes.size());
  return aegis::core::Guid(bytes).toString();
}

static bool isBuiltinPlumbing(const char* topicName) {
  return (topicName == nullptr) || (std::strncmp(topicName, "DCPS", 4U) == 0);
}

namespace aegis::dds {

BuiltinDiscoveryReader::BuiltinDiscoveryReader(DdsParticipant* participant, core::SampleDispatcher* dispatcher,
                                               std::shared_ptr<core::IMonotonicClock> clock,
                                               health::DiscoveryInventory* inventory)
    : participant_(participant), dispatcher_(dispatcher), clock_(std::move(clock)), inventory_(inventory) {}

BuiltinDiscoveryReader::~BuiltinDiscoveryReader() { stop(); }

void BuiltinDiscoveryReader::onDataAvailableTrampoline(dds_entity_t reader, void* argument) {
  static_cast<void>(reader);
  BuiltinDiscoveryReader* self = static_cast<BuiltinDiscoveryReader*>(argument);
  self->pending_.store(true, std::memory_order_release);
  if (self->dispatcher_ != nullptr) {
    self->dispatcher_->signal();
  }
}

void BuiltinDiscoveryReader::start() {
  if (running_.exchange(true)) {
    return;
  }
  const dds_entity_t native = participant_->nativeHandle();
  dds_get_instance_handle(native, &selfParticipantHandle_);

  if (dispatcher_ != nullptr) {
    dispatcher_->registerDrainable(this);
  }

  dds_listener_t* listener = dds_create_listener(this);
  dds_lset_data_available(listener, &BuiltinDiscoveryReader::onDataAvailableTrampoline);
  reader_ = dds_create_reader(native, DDS_BUILTIN_TOPIC_DCPSPUBLICATION, nullptr, listener);
  dds_delete_listener(listener);
  // Instances that were discovered before this reader existed are already in
  // the builtin reader's history; force one drain rather than waiting for the
  // next remote change.
  pending_.store(true, std::memory_order_release);
  if (dispatcher_ != nullptr) {
    dispatcher_->signal();
  }
}

void BuiltinDiscoveryReader::stop() {
  if (!running_.exchange(false)) {
    return;
  }
  if (dispatcher_ != nullptr) {
    dispatcher_->unregisterDrainable(this);
  }
  if (reader_ > 0) {
    dds_set_listener(reader_, nullptr);
    dds_delete(reader_);
    reader_ = 0;
  }
}

std::size_t BuiltinDiscoveryReader::drain() {
  if (!running_.load(std::memory_order_acquire)) {
    return 0U;
  }
  if (!pending_.exchange(false, std::memory_order_acq_rel)) {
    return 0U;
  }

  const uint64_t nowNs = clock_->nowNanos();
  std::size_t drained = 0U;
  while (true) {
    void* samples[kTakeBatch] = {};
    dds_sample_info_t infos[kTakeBatch];
    const int32_t taken = dds_take(reader_, samples, infos, kTakeBatch, kTakeBatch);
    if (taken <= 0) {
      break;
    }
    for (int32_t i = 0; i < taken; ++i) {
      const dds_builtintopic_endpoint_t* endpoint = static_cast<const dds_builtintopic_endpoint_t*>(samples[i]);
      const std::string guid = guidText(endpoint->key);
      if (!infos[i].valid_data || (infos[i].instance_state != DDS_IST_ALIVE)) {
        // Dispose is key-only: topic_name is not valid here, which is exactly
        // why the inventory caches identity by GUID.
        inventory_->removeByGuid(guid);
        continue;
      }
      if (isBuiltinPlumbing(endpoint->topic_name) ||
          (endpoint->participant_instance_handle == selfParticipantHandle_)) {
        continue;
      }
      health::WriterIdentity writer;
      writer.guid = guid;
      writer.participantGuid = guidText(endpoint->participant_key);
      writer.topicName = (endpoint->topic_name != nullptr) ? endpoint->topic_name : "";
      writer.typeName = (endpoint->type_name != nullptr) ? endpoint->type_name : "";
      writer.alive = true;
      writer.firstSeenMonotonicNs = nowNs;
      writer.lastSeenMonotonicNs = nowNs;
      inventory_->upsert(writer);
    }
    dds_return_loan(reader_, samples, taken);
    drained += static_cast<std::size_t>(taken);
  }
  return drained;
}

}  // namespace aegis::dds
