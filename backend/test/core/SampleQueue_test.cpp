#include "aegis/core/SampleQueue.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <thread>
#include <vector>

static aegis::core::SampleEnvelope<int32_t> envelope(int32_t value) {
  aegis::core::SampleEnvelope<int32_t> item;
  item.data = value;
  item.meta.receptionMonotonicNs = static_cast<uint64_t>(value);
  item.meta.channelId = "GlobalPose";
  return item;
}

TEST(SampleQueueTest, DrainsPushedSamplesInOrder) {
  // GIVEN: a queue with room for four samples
  aegis::core::SampleQueue<int32_t> queue(4U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
  batch.push_back(envelope(1));
  batch.push_back(envelope(2));
  batch.push_back(envelope(3));

  // WHEN: the batch is pushed and then drained
  const std::size_t dropped = queue.pushBatch(std::move(batch));
  std::vector<aegis::core::SampleEnvelope<int32_t>> out;
  const std::size_t drained = queue.drainInto(&out);

  // THEN: nothing is dropped and order is preserved
  EXPECT_EQ(dropped, 0U);
  ASSERT_EQ(drained, 3U);
  EXPECT_EQ(out[0].data, 1);
  EXPECT_EQ(out[1].data, 2);
  EXPECT_EQ(out[2].data, 3);
}

TEST(SampleQueueTest, DropsNewestOnceCapacityIsReached) {
  // GIVEN: a queue holding at most two samples
  aegis::core::SampleQueue<int32_t> queue(2U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
  batch.push_back(envelope(1));
  batch.push_back(envelope(2));
  batch.push_back(envelope(3));
  batch.push_back(envelope(4));

  // WHEN: an over-capacity batch is pushed
  const std::size_t dropped = queue.pushBatch(std::move(batch));

  // THEN: the OLDEST two survive and the newest are shed and counted, which is
  // what keeps the DDS listener non-blocking and teardown deadlock-free
  EXPECT_EQ(dropped, 2U);
  EXPECT_EQ(queue.droppedCount(), 2U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> out;
  ASSERT_EQ(queue.drainInto(&out), 2U);
  EXPECT_EQ(out[0].data, 1);
  EXPECT_EQ(out[1].data, 2);
}

TEST(SampleQueueTest, AccumulatesDropCountAcrossPushes) {
  // GIVEN: a single-slot queue that is never drained
  aegis::core::SampleQueue<int32_t> queue(1U);

  // WHEN: three separate batches are pushed
  for (int32_t i = 0; i < 3; ++i) {
    std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
    batch.push_back(envelope(i));
    queue.pushBatch(std::move(batch));
  }

  // THEN: the drop total accumulates rather than resetting per push
  EXPECT_EQ(queue.droppedCount(), 2U);
}

TEST(SampleQueueTest, ReportsHighWaterMark) {
  // GIVEN: a queue that has held three samples at once
  aegis::core::SampleQueue<int32_t> queue(8U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
  batch.push_back(envelope(1));
  batch.push_back(envelope(2));
  batch.push_back(envelope(3));
  queue.pushBatch(std::move(batch));

  // WHEN: it is drained empty
  std::vector<aegis::core::SampleEnvelope<int32_t>> out;
  queue.drainInto(&out);

  // THEN: the peak depth is retained for capacity tuning
  EXPECT_EQ(queue.highWaterMark(), 3U);
  EXPECT_EQ(queue.size(), 0U);
}

TEST(SampleQueueTest, RejectsPushesAfterShutdown) {
  // GIVEN: a queue that has been shut down
  aegis::core::SampleQueue<int32_t> queue(4U);
  queue.shutdown();
  std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
  batch.push_back(envelope(1));

  // WHEN: a further push arrives, as a late listener callback would
  const std::size_t dropped = queue.pushBatch(std::move(batch));

  // THEN: it is dropped rather than retained, and never blocks
  EXPECT_EQ(dropped, 1U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> out;
  EXPECT_EQ(queue.drainInto(&out), 0U);
}

TEST(SampleQueueTest, ToleratesNullDrainTarget) {
  // GIVEN: a queue holding a sample
  aegis::core::SampleQueue<int32_t> queue(4U);
  std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
  batch.push_back(envelope(1));
  queue.pushBatch(std::move(batch));

  // WHEN: drained into a null destination
  const std::size_t drained = queue.drainInto(nullptr);

  // THEN: it reports nothing drained instead of dereferencing
  EXPECT_EQ(drained, 0U);
  EXPECT_EQ(queue.size(), 1U);
}

TEST(SampleQueueTest, IsSafeUnderConcurrentProducerAndConsumer) {
  // GIVEN: a queue shared between one producer and one consumer thread
  aegis::core::SampleQueue<int32_t> queue(64U);
  const int32_t total = 2000;
  std::size_t received = 0U;

  // WHEN: they run concurrently
  std::thread producer([&] {
    for (int32_t i = 0; i < total; ++i) {
      std::vector<aegis::core::SampleEnvelope<int32_t>> batch;
      batch.push_back(envelope(i));
      queue.pushBatch(std::move(batch));
    }
  });

  std::vector<aegis::core::SampleEnvelope<int32_t>> out;
  while (static_cast<int32_t>(received + queue.droppedCount()) < total) {
    received += queue.drainInto(&out);
  }
  producer.join();
  received += queue.drainInto(&out);

  // THEN: every sample is either delivered or accounted as dropped
  EXPECT_EQ(static_cast<int32_t>(received + queue.droppedCount()), total);
}
