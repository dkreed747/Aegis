#ifndef AEGIS_CORE_SAMPLEQUEUE_HPP_
#define AEGIS_CORE_SAMPLEQUEUE_HPP_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

#include "aegis/core/SampleMeta.hpp"

namespace aegis::core {

template <class DataType>
struct SampleEnvelope {
  DataType data;
  SampleMeta meta;
};

//! \brief Bounded producer/consumer handoff from a DDS listener thread.
//!
//! Mutex plus buffer swap rather than lock-free, deliberately. At a few hundred
//! samples per second an uncontended mutex acquire is invisible next to copying
//! a UMAA struct with string and vector members, and a lock-free ring still
//! needs a futex for the consumer to sleep on. The hazard a naive mutex queue
//! has -- the consumer holding the lock while it works -- is removed
//! structurally: drainInto swaps the whole buffer out and processes outside.
//!
//! Overflow drops the newest sample and counts it. That is a CORRECTNESS
//! requirement, not tuning: teardown detaches listeners and waits for in-flight
//! callbacks to quiesce, so a listener blocked on a full queue whose consumer
//! has already stopped would deadlock. Dropping also keeps the loss visible as
//! droppedCount instead of lying about sample age.
template <class DataType>
class SampleQueue {
 public:
  explicit SampleQueue(std::size_t capacity) : capacity_(capacity) {
    buffer_.reserve(capacity);
  }

  SampleQueue(const SampleQueue&) = delete;
  SampleQueue& operator=(const SampleQueue&) = delete;

  //! \brief Producer side. Returns the number of samples dropped.
  std::size_t pushBatch(std::vector<SampleEnvelope<DataType>>&& batch) {
    std::size_t dropped = 0U;
    {
      std::scoped_lock lock(mutex_);
      if (shutdown_) {
        return batch.size();
      }
      for (std::size_t i = 0U; i < batch.size(); ++i) {
        if (buffer_.size() >= capacity_) {
          ++dropped;
          continue;
        }
        buffer_.push_back(std::move(batch[i]));
      }
      if (buffer_.size() > highWaterMark_) {
        highWaterMark_ = buffer_.size();
      }
    }
    dropped_.fetch_add(dropped, std::memory_order_relaxed);
    return dropped;
  }

  //! \brief Consumer side. Swaps the buffer out; never holds the lock while
  //! the caller processes.
  std::size_t drainInto(std::vector<SampleEnvelope<DataType>>* out) {
    if (out == nullptr) {
      return 0U;
    }
    out->clear();
    {
      std::scoped_lock lock(mutex_);
      buffer_.swap(*out);
      // Reserve INSIDE the lock. Doing it after unlocking races a producer
      // that has already re-acquired the lock and started push_back-ing:
      // the reallocation moves the buffer out from under it and samples are
      // silently lost.
      buffer_.reserve(capacity_);
    }
    return out->size();
  }

  void shutdown() {
    std::scoped_lock lock(mutex_);
    shutdown_ = true;
    buffer_.clear();
  }

  std::size_t size() const {
    std::scoped_lock lock(mutex_);
    return buffer_.size();
  }

  uint64_t droppedCount() const {
    return dropped_.load(std::memory_order_relaxed);
  }
  std::size_t highWaterMark() const {
    std::scoped_lock lock(mutex_);
    return highWaterMark_;
  }
  std::size_t capacity() const { return capacity_; }

 private:
  mutable std::mutex mutex_;
  std::vector<SampleEnvelope<DataType>> buffer_;
  std::size_t capacity_;
  std::size_t highWaterMark_ = 0U;
  std::atomic<uint64_t> dropped_{0U};
  bool shutdown_ = false;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_SAMPLEQUEUE_HPP_
