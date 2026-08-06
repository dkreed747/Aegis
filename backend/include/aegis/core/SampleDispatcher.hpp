#ifndef AEGIS_CORE_SAMPLEDISPATCHER_HPP_
#define AEGIS_CORE_SAMPLEDISPATCHER_HPP_

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "aegis/core/IDrainable.hpp"
#include "aegis/core/IMonotonicClock.hpp"

namespace aegis::core {

//! \brief The single thread that drains every reader and advances derived
//! state.
//!
//! Exactly one dispatch thread is the largest simplifying decision in the
//! backend. It gives total ordering across topics, which makes every assembler,
//! the specialization index, and the state store single-writer -- so none of
//! them need a lock at all. At the scoped topic set this is a few hundred
//! samples per second, three orders of magnitude inside what one thread
//! handles.
//!
//! The periodic tick doubles as the freshness re-evaluation and snapshot flush,
//! so staleness needs no timer thread of its own.
class SampleDispatcher {
 public:
  SampleDispatcher(std::shared_ptr<IMonotonicClock> clock,
                   std::chrono::milliseconds tickInterval);
  ~SampleDispatcher();

  SampleDispatcher(const SampleDispatcher&) = delete;
  SampleDispatcher& operator=(const SampleDispatcher&) = delete;

  void registerDrainable(IDrainable* drainable);

  //! \brief Removes a drainable, blocking until it is guaranteed not to be
  //! mid-drain. A reader calls this from stop() so that destroying it cannot
  //! leave the dispatch thread holding a dangling IDrainable -- which would
  //! surface as "pure virtual method called".
  void unregisterDrainable(IDrainable* drainable);

  void setTickHandler(std::function<void(uint64_t)> onTick);

  void start();

  //! \brief Idempotent. Wakes the thread, drains once more, then joins.
  void stop();

  //! \brief Wake the dispatch thread. Safe to call from a DDS listener thread.
  void signal();

  bool isRunning() const;

  //! \brief True only on the dispatch thread. Used by debug assertions and by
  //! tests proving that decode never runs on a Cyclone thread.
  bool isDispatchThread() const;

  uint64_t tickCount() const;

 private:
  void run();
  std::size_t drainAll();

  std::shared_ptr<IMonotonicClock> clock_;
  std::chrono::milliseconds tickInterval_;
  std::vector<IDrainable*> drainables_;
  std::function<void(uint64_t)> onTick_;

  mutable std::mutex mutex_;
  std::condition_variable condition_;
  bool pending_ = false;

  // Guards drainables_ against concurrent registration and drain. Separate
  // from mutex_ so a drain never blocks signal() from a DDS listener thread.
  mutable std::mutex drainablesMutex_;
  std::atomic<bool> running_{false};
  std::atomic<uint64_t> tickCount_{0U};
  std::thread thread_;
  std::atomic<std::thread::id> dispatchThreadId_{std::thread::id()};
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_SAMPLEDISPATCHER_HPP_
