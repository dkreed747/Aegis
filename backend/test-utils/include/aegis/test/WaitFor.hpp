#ifndef AEGIS_TEST_WAITFOR_HPP_
#define AEGIS_TEST_WAITFOR_HPP_

#include <chrono>
#include <functional>
#include <thread>

namespace aegis::test {

//! \brief Blocks until \p predicate holds or the deadline passes.
//!
//! Replaces the fixed `usleep(10000)` pattern. Two wins: the fast path returns
//! in about a millisecond instead of always paying ten, and a genuine failure
//! reports at the assertion rather than flaking or hanging.
//!
//! Test bodies must not call sleep directly -- if you need to wait for
//! something, express what you are waiting FOR.
inline bool waitFor(const std::function<bool()>& predicate,
                    std::chrono::milliseconds timeout = std::chrono::milliseconds(5000),
                    std::chrono::milliseconds poll = std::chrono::milliseconds(1)) {
  const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (predicate()) {
      return true;
    }
    std::this_thread::sleep_for(poll);
  }
  return predicate();
}

}  // namespace aegis::test

#endif  // AEGIS_TEST_WAITFOR_HPP_
