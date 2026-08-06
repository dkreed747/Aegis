#include "aegis/state/ChannelSeries.hpp"

namespace aegis::state {

ChannelSeries::ChannelSeries(uint32_t capacity) : capacity_((capacity == 0U) ? 1U : capacity) {
  ring_.resize(capacity_);
}

void ChannelSeries::append(int64_t tMs, core::flt32_t value) {
  const std::size_t writeIndex = (head_ + count_) % capacity_;
  ring_[writeIndex] = Sample{tMs, value};
  if (count_ == capacity_) {
    head_ = (head_ + 1U) % capacity_;
  } else {
    ++count_;
  }
  ++sequence_;
}

uint64_t ChannelSeries::lastSequence() const { return sequence_; }

std::size_t ChannelSeries::size() const { return count_; }

uint32_t ChannelSeries::capacity() const { return capacity_; }

std::vector<ChannelSeries::Sample> ChannelSeries::copyWindow(int64_t fromMs, int64_t toMs) const {
  std::vector<Sample> out;
  for (std::size_t i = 0U; i < count_; ++i) {
    const Sample& sample = ring_[(head_ + i) % capacity_];
    if ((sample.tMs >= fromMs) && (sample.tMs <= toMs)) {
      out.push_back(sample);
    }
  }
  return out;
}

std::vector<ChannelSeries::Sample> ChannelSeries::copySince(uint64_t sequence) const {
  std::vector<Sample> out;
  if (sequence >= sequence_) {
    return out;
  }
  uint64_t missed = sequence_ - sequence;
  if (missed > count_) {
    missed = count_;
  }
  const std::size_t start = count_ - static_cast<std::size_t>(missed);
  for (std::size_t i = start; i < count_; ++i) {
    out.push_back(ring_[(head_ + i) % capacity_]);
  }
  return out;
}

}  // namespace aegis::state
