#include "aegis/state/ChannelSeries.hpp"

#include <gtest/gtest.h>

TEST(ChannelSeriesTest, AppendsAndReadsBackInOrder) {
  // GIVEN: an empty series
  aegis::state::ChannelSeries series(8U);

  // WHEN: three samples arrive
  series.append(100, 1.0F);
  series.append(200, 2.0F);
  series.append(300, 3.0F);

  // THEN: a full-window copy returns them oldest first
  const std::vector<aegis::state::ChannelSeries::Sample> window = series.copyWindow(0, 1000);
  ASSERT_EQ(window.size(), 3U);
  EXPECT_EQ(window[0].tMs, 100);
  EXPECT_EQ(window[2].tMs, 300);
  EXPECT_FLOAT_EQ(window[2].value, 3.0F);
}

TEST(ChannelSeriesTest, WrapsAroundDroppingTheOldest) {
  // GIVEN: a capacity-4 series
  aegis::state::ChannelSeries series(4U);

  // WHEN: six samples arrive
  for (int64_t i = 1; i <= 6; ++i) {
    series.append(i * 100, static_cast<aegis::core::flt32_t>(i));
  }

  // THEN: only the newest four remain, still oldest first
  const std::vector<aegis::state::ChannelSeries::Sample> window = series.copyWindow(0, 1000);
  ASSERT_EQ(window.size(), 4U);
  EXPECT_EQ(window.front().tMs, 300);
  EXPECT_EQ(window.back().tMs, 600);
  EXPECT_EQ(series.size(), 4U);
}

TEST(ChannelSeriesTest, SequenceCountsEveryAppendEvenAfterWrap) {
  // GIVEN: a capacity-2 series
  aegis::state::ChannelSeries series(2U);

  // WHEN: five samples arrive
  for (int64_t i = 0; i < 5; ++i) {
    series.append(i, 0.0F);
  }

  // THEN: the sequence keeps counting past the capacity
  EXPECT_EQ(series.lastSequence(), 5U);
}

TEST(ChannelSeriesTest, WindowEdgesAreInclusive) {
  // GIVEN: samples at 100/200/300
  aegis::state::ChannelSeries series(8U);
  series.append(100, 1.0F);
  series.append(200, 2.0F);
  series.append(300, 3.0F);

  // WHEN: the window is exactly [100, 200]
  const std::vector<aegis::state::ChannelSeries::Sample> window = series.copyWindow(100, 200);

  // THEN: both edge samples are included and 300 is not
  ASSERT_EQ(window.size(), 2U);
  EXPECT_EQ(window[0].tMs, 100);
  EXPECT_EQ(window[1].tMs, 200);
}

TEST(ChannelSeriesTest, CopySinceReturnsOnlyWhatWasMissed) {
  // GIVEN: a series with four samples
  aegis::state::ChannelSeries series(8U);
  for (int64_t i = 1; i <= 4; ++i) {
    series.append(i * 10, static_cast<aegis::core::flt32_t>(i));
  }

  // WHEN: a client that saw sequence 2 asks for the rest
  const std::vector<aegis::state::ChannelSeries::Sample> missed = series.copySince(2U);

  // THEN: it gets samples 3 and 4 only
  ASSERT_EQ(missed.size(), 2U);
  EXPECT_EQ(missed[0].tMs, 30);
  EXPECT_EQ(missed[1].tMs, 40);
}

TEST(ChannelSeriesTest, CopySinceClampsToWhatTheRingStillHolds) {
  // GIVEN: a capacity-2 series that has wrapped far past sequence 1
  aegis::state::ChannelSeries series(2U);
  for (int64_t i = 1; i <= 6; ++i) {
    series.append(i * 10, static_cast<aegis::core::flt32_t>(i));
  }

  // WHEN: a long-gone client asks since sequence 1
  const std::vector<aegis::state::ChannelSeries::Sample> missed = series.copySince(1U);

  // THEN: it gets the two samples that still exist, not an out-of-range read
  ASSERT_EQ(missed.size(), 2U);
  EXPECT_EQ(missed[0].tMs, 50);
  EXPECT_EQ(missed[1].tMs, 60);
}

TEST(ChannelSeriesTest, CopySinceCurrentSequenceIsEmpty) {
  // GIVEN: a series with two samples
  aegis::state::ChannelSeries series(4U);
  series.append(10, 1.0F);
  series.append(20, 2.0F);

  // WHEN: a caller is already up to date
  const std::vector<aegis::state::ChannelSeries::Sample> missed = series.copySince(series.lastSequence());

  // THEN: nothing comes back
  EXPECT_TRUE(missed.empty());
}
