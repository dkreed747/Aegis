#include "aegis/core/SampleDispatcher.hpp"

#include <utility>

static const uint32_t kMaxDrainPassesPerTick = 8U;

namespace aegis::core {

SampleDispatcher::SampleDispatcher(std::shared_ptr<IMonotonicClock> clock,
                                   std::chrono::milliseconds tickInterval)
    : clock_(std::move(clock)), tickInterval_(tickInterval) {}

SampleDispatcher::~SampleDispatcher() { stop(); }

void SampleDispatcher::registerDrainable(IDrainable* drainable) {
  if (drainable == nullptr) {
    return;
  }
  std::scoped_lock lock(drainablesMutex_);
  drainables_.push_back(drainable);
}

void SampleDispatcher::unregisterDrainable(IDrainable* drainable) {
  if (drainable == nullptr) {
    return;
  }
  // Taking the same lock drainAll() holds is what makes this a barrier: once
  // we own it, no drain is in progress, so the caller may safely destruct.
  std::scoped_lock lock(drainablesMutex_);
  for (std::size_t i = 0U; i < drainables_.size(); ++i) {
    if (drainables_[i] == drainable) {
      drainables_.erase(drainables_.begin() + static_cast<std::ptrdiff_t>(i));
      return;
    }
  }
}

void SampleDispatcher::setTickHandler(std::function<void(uint64_t)> onTick) {
  onTick_ = std::move(onTick);
}

void SampleDispatcher::start() {
  if (running_.exchange(true)) {
    return;
  }
  thread_ = std::thread(&SampleDispatcher::run, this);
}

void SampleDispatcher::stop() {
  if (!running_.exchange(false)) {
    return;
  }
  {
    std::scoped_lock lock(mutex_);
    pending_ = true;
  }
  condition_.notify_all();
  if (thread_.joinable()) {
    thread_.join();
  }
  // Final drain so samples already handed off are not silently discarded.
  drainAll();
}

void SampleDispatcher::signal() {
  {
    std::scoped_lock lock(mutex_);
    pending_ = true;
  }
  condition_.notify_one();
}

bool SampleDispatcher::isRunning() const {
  return running_.load(std::memory_order_acquire);
}

bool SampleDispatcher::isDispatchThread() const {
  return dispatchThreadId_.load(std::memory_order_acquire) ==
         std::this_thread::get_id();
}

uint64_t SampleDispatcher::tickCount() const {
  return tickCount_.load(std::memory_order_relaxed);
}

std::size_t SampleDispatcher::drainAll() {
  std::scoped_lock lock(drainablesMutex_);
  std::size_t total = 0U;
  for (std::size_t i = 0U; i < drainables_.size(); ++i) {
    total += drainables_[i]->drain();
  }
  return total;
}

void SampleDispatcher::run() {
  dispatchThreadId_.store(std::this_thread::get_id(),
                          std::memory_order_release);
  while (running_.load(std::memory_order_acquire)) {
    {
      std::unique_lock<std::mutex> lock(mutex_);
      condition_.wait_for(lock, tickInterval_, [this] { return pending_; });
      pending_ = false;
    }

    // Drain a BOUNDED number of passes. Draining "until quiescent" looks
    // tempting but under a writer that publishes faster than one pass takes,
    // the loop never exits: the tick handler stops running (so the snapshot
    // and freshness evaluation freeze), and repeatedly re-acquiring
    // drainablesMutex_ starves unregisterDrainable. Bounding it guarantees
    // forward progress for both; leftover samples are picked up next tick,
    // which is at worst tickInterval_ of extra latency.
    for (uint32_t pass = 0U; pass < kMaxDrainPassesPerTick; ++pass) {
      if (!running_.load(std::memory_order_acquire)) {
        break;
      }
      if (drainAll() == 0U) {
        break;
      }
    }

    tickCount_.fetch_add(1U, std::memory_order_relaxed);
    if (onTick_) {
      onTick_(clock_->nowNanos());
    }
  }
}

}  // namespace aegis::core
