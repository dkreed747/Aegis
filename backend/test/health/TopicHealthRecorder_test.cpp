#include "aegis/health/TopicHealthRecorder.hpp"

#include <gtest/gtest.h>

#include <cstdint>

static const uint64_t kNanosPerSecond = 1000000000ULL;

static aegis::health::TopicHealthRecorder makeRecorder() {
  return aegis::health::TopicHealthRecorder(
      "GlobalPose", "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType",
      "GlobalPoseReportType", 2.0, 10.0);
}

TEST(TopicHealthRecorderTest, StartsNeverSeen) {
  // GIVEN: a freshly constructed recorder
  aegis::health::TopicHealthRecorder recorder = makeRecorder();

  // WHEN: it is snapshotted before anything happens
  const aegis::health::TopicHealthRecord record = recorder.snapshot(0U, 0);

  // THEN: it carries its identity and reports NEVER_SEEN
  EXPECT_EQ(record.channelId, "GlobalPose");
  EXPECT_EQ(record.topicName,
            "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType");
  EXPECT_EQ(record.liveness, aegis::health::TopicLiveness::NEVER_SEEN);
  EXPECT_FALSE(record.lastSampleMonotonicNs.has_value());
}

TEST(TopicHealthRecorderTest, KeepsMatchedAndAliveCountsSeparate) {
  // GIVEN: a recorder matched to two writers, only one of them asserting
  // liveliness -- one process is discovered but has stopped publishing
  aegis::health::TopicHealthRecorder recorder = makeRecorder();
  aegis::core::MatchEvent match;
  match.currentCount = 2;
  match.totalCount = 3;
  aegis::core::LivelinessEvent liveliness;
  liveliness.aliveCount = 1;
  liveliness.notAliveCount = 1;

  // WHEN: both callbacks fire
  recorder.onSubscriptionMatched(match);
  recorder.onLivelinessChanged(liveliness);

  // THEN: the two are recorded independently. umaa-cpp collapses these into a
  // single matchedSenders field, which makes a hung writer and a QoS mismatch
  // indistinguishable.
  const aegis::health::TopicHealthRecord record = recorder.snapshot(0U, 0);
  EXPECT_EQ(record.matchedWriterCount, 2);
  EXPECT_EQ(record.totalMatchCount, 3);
  EXPECT_EQ(record.aliveWriterCount, 1);
  EXPECT_EQ(record.notAliveWriterCount, 1);
}

TEST(TopicHealthRecorderTest, AccumulatesSampleAndDropCounts) {
  // GIVEN: a matched recorder
  aegis::health::TopicHealthRecorder recorder = makeRecorder();
  aegis::core::MatchEvent match;
  match.currentCount = 1;
  recorder.onSubscriptionMatched(match);

  // WHEN: two takes report samples, key-only notifications, and queue drops
  recorder.recordReceived(5U, 1U, 2U, kNanosPerSecond, 1700000000000000000LL);
  recorder.recordReceived(3U, 0U, 1U, 2U * kNanosPerSecond,
                          1700000001000000000LL);

  // THEN: totals accumulate and the newest reception time wins
  const aegis::health::TopicHealthRecord record =
      recorder.snapshot(2U * kNanosPerSecond, 0);
  EXPECT_EQ(record.sampleCount, 8U);
  EXPECT_EQ(record.keyOnlySampleCount, 1U);
  EXPECT_EQ(record.droppedByQueueCount, 3U);
  ASSERT_TRUE(record.lastSampleMonotonicNs.has_value());
  EXPECT_EQ(record.lastSampleMonotonicNs.value(), 2U * kNanosPerSecond);
  ASSERT_TRUE(record.lastSampleSourceEpochNs.has_value());
  EXPECT_EQ(record.lastSampleSourceEpochNs.value(), 1700000001000000000LL);
}

TEST(TopicHealthRecorderTest, RecordsIncompatibleQosPolicy) {
  // GIVEN: a recorder whose reader requested QoS no writer offers
  aegis::health::TopicHealthRecorder recorder = makeRecorder();

  // WHEN: the incompatible-QoS callback fires naming the offending policy
  recorder.onRequestedIncompatibleQos(4, 11);

  // THEN: both the count and the policy id survive for the UI tooltip
  const aegis::health::TopicHealthRecord record = recorder.snapshot(0U, 0);
  EXPECT_EQ(record.incompatibleQosCount, 4);
  EXPECT_EQ(record.lastIncompatibleQosPolicyId, 11);
}

TEST(TopicHealthRecorderTest, RecordsLostRejectedAndDeadlineCounters) {
  // GIVEN: a recorder that has seen several degraded-delivery statuses
  aegis::health::TopicHealthRecorder recorder = makeRecorder();

  // WHEN: each status callback fires
  recorder.onSampleLost(7);
  recorder.onSampleRejected(2, 3);
  recorder.onRequestedDeadlineMissed(5);
  recorder.recordReadError();

  // THEN: every counter is captured from the callback rather than polled.
  // ddscxx clears a status before invoking its listener, so a later poll of
  // sample_lost_status() would read an already-consumed value.
  const aegis::health::TopicHealthRecord record = recorder.snapshot(0U, 0);
  EXPECT_EQ(record.sampleLostCount, 7);
  EXPECT_EQ(record.sampleRejectedCount, 2);
  EXPECT_EQ(record.lastSampleRejectedReason, 3);
  EXPECT_EQ(record.deadlineMissedCount, 5);
  EXPECT_EQ(record.readErrorCount, 1U);
}

TEST(TopicHealthRecorderTest, DerivesLivenessFromTheSuppliedClock) {
  // GIVEN: a matched recorder with one sample at t=1s
  aegis::health::TopicHealthRecorder recorder = makeRecorder();
  aegis::core::MatchEvent match;
  match.currentCount = 1;
  recorder.onSubscriptionMatched(match);
  recorder.recordReceived(1U, 0U, 0U, kNanosPerSecond, 0);

  // WHEN: it is snapshotted at 1.5 s and again at 12 s
  const aegis::health::TopicHealthRecord fresh =
      recorder.snapshot(kNanosPerSecond + (kNanosPerSecond / 2U), 0);
  const aegis::health::TopicHealthRecord old =
      recorder.snapshot(12U * kNanosPerSecond, 0);

  // THEN: liveness is derived on read, so no timer thread is needed for
  // staleness at all
  EXPECT_EQ(fresh.liveness, aegis::health::TopicLiveness::LIVE);
  EXPECT_EQ(old.liveness, aegis::health::TopicLiveness::DEAD);
}

TEST(TopicHealthRecorderTest, MarksUnsupportedTypeWithoutFailingToStart) {
  // GIVEN: a recorder for a configured topic whose type is not compiled in
  aegis::health::TopicHealthRecorder recorder = makeRecorder();

  // WHEN: it is marked unsupported
  recorder.markUnsupportedType();

  // THEN: it reports UNSUPPORTED_TYPE, so one unknown entry in a topic list
  // surfaces as a diagnosis instead of preventing the monitor from booting
  const aegis::health::TopicHealthRecord record = recorder.snapshot(0U, 0);
  EXPECT_EQ(record.liveness, aegis::health::TopicLiveness::UNSUPPORTED_TYPE);
}
