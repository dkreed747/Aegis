#ifndef AEGIS_TEST_MOCKMONOTONICCLOCK_HPP_
#define AEGIS_TEST_MOCKMONOTONICCLOCK_HPP_

#include <gmock/gmock.h>

#include <cstdint>

#include "aegis/core/IMonotonicClock.hpp"

namespace aegis::test {

class MockMonotonicClock : public ::aegis::core::IMonotonicClock {
 public:
  MOCK_METHOD(uint64_t, nowNanos, (), (const, override));
};

//! \brief Manually advanced clock for age and staleness tests.
//!
//! Preferred over MockMonotonicClock wherever a test needs time to move
//! forward across several steps, because EXPECT_CALL sequences of returning
//! clocks obscure what the test is actually asserting.
class FakeMonotonicClock : public ::aegis::core::IMonotonicClock {
 public:
  uint64_t nowNanos() const override { return nowNanos_; }
  void setNanos(uint64_t nanos) { nowNanos_ = nanos; }
  void advanceMillis(uint64_t millis) { nowNanos_ += millis * 1000000ULL; }

 private:
  uint64_t nowNanos_ = 0U;
};

}  // namespace aegis::test

#endif  // AEGIS_TEST_MOCKMONOTONICCLOCK_HPP_
