#ifndef AEGIS_STATE_CHANNELSERIES_HPP_
#define AEGIS_STATE_CHANNELSERIES_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "aegis/core/Types.hpp"

namespace aegis::state {

//! \brief Fixed-capacity time series for one channel.
//!
//! Appends are reception-ordered, so the ring is time-ordered by
//! construction and window queries are a single pass. flt32_t keeps
//! 13 channels x 3600 samples around half a megabyte per vehicle.
//!
//! Written deliberately instead of reusing arlcore::DataRingBuffer, whose
//! front(uint32_t) has an operator-precedence defect that can throw.
class ChannelSeries {
 public:
  struct Sample {
    int64_t tMs = 0;
    core::flt32_t value = 0.0F;
  };

  explicit ChannelSeries(uint32_t capacity);

  void append(int64_t tMs, core::flt32_t value);

  //! \brief Monotonic count of appends since construction; a client that
  //! remembers the last sequence it saw can ask what it missed.
  uint64_t lastSequence() const;

  std::size_t size() const;
  uint32_t capacity() const;

  //! \brief Samples with tMs in [fromMs, toMs], oldest first.
  std::vector<Sample> copyWindow(int64_t fromMs, int64_t toMs) const;

  //! \brief The samples appended after \p sequence, oldest first, clamped to
  //! what the ring still holds.
  std::vector<Sample> copySince(uint64_t sequence) const;

 private:
  std::vector<Sample> ring_;
  uint32_t capacity_;
  std::size_t head_ = 0U;
  std::size_t count_ = 0U;
  uint64_t sequence_ = 0U;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_CHANNELSERIES_HPP_
