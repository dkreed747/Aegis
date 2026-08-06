#include "aegis/health/FreshnessPolicy.hpp"

#include <gtest/gtest.h>

#include <cstdint>

static const uint64_t kNanosPerSecond = 1000000000ULL;

static aegis::health::TopicHealthRecord matchedRecord(uint64_t lastSampleNs,
                                                      uint64_t sampleCount) {
  aegis::health::TopicHealthRecord record;
  record.channelId = "GlobalPose";
  record.configured = true;
  record.matchedWriterCount = 1;
  record.sampleCount = sampleCount;
  record.staleAfterS = 2.0;
  record.deadAfterS = 10.0;
  if (sampleCount > 0U) {
    record.lastSampleMonotonicNs = lastSampleNs;
  }
  return record;
}

TEST(FreshnessPolicyTest, ReportsNeverSeenWithNoWriterAndNoSample) {
  // GIVEN: a configured topic nobody publishes and nothing has arrived on
  aegis::health::TopicHealthRecord record = matchedRecord(0U, 0U);
  record.matchedWriterCount = 0;

  // WHEN: liveness is evaluated with no writer discovered either
  const aegis::health::TopicLiveness liveness =
      aegis::health::evaluateLiveness(record, 5U * kNanosPerSecond, 0);

  // THEN: it is NEVER_SEEN, which the UI renders as a red em dash
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::NEVER_SEEN);
}

TEST(FreshnessPolicyTest, ReportsWriterPresentNotMatchedOnQosIncompatibility) {
  // GIVEN: discovery sees a writer but our reader matched none of them
  aegis::health::TopicHealthRecord record = matchedRecord(0U, 0U);
  record.matchedWriterCount = 0;

  // WHEN: liveness is evaluated with one writer visible to discovery
  const aegis::health::TopicLiveness liveness =
      aegis::health::evaluateLiveness(record, 5U * kNanosPerSecond, 1);

  // THEN: the disagreement is surfaced rather than reported as simply dead --
  // this is the QoS-mismatch diagnosis a purely reader-side model cannot make
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::WRITER_PRESENT_NOT_MATCHED);
}

TEST(FreshnessPolicyTest, DistinguishesDisconnectedWriterFromNeverSeen) {
  // GIVEN: a topic that received samples but has since lost every writer
  aegis::health::TopicHealthRecord record = matchedRecord(kNanosPerSecond, 42U);
  record.matchedWriterCount = 0;

  // WHEN: liveness is evaluated
  const aegis::health::TopicLiveness liveness =
      aegis::health::evaluateLiveness(record, 5U * kNanosPerSecond, 0);

  // THEN: it is NO_WRITERS, a different tooltip from NEVER_SEEN
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::NO_WRITERS);
}

TEST(FreshnessPolicyTest, ReportsLiveInsideTheStaleThreshold) {
  // GIVEN: a matched topic whose last sample is 0.5 s old against a 2 s bound
  const aegis::health::TopicHealthRecord record =
      matchedRecord(kNanosPerSecond, 10U);

  // WHEN: liveness is evaluated half a second later
  const aegis::health::TopicLiveness liveness = aegis::health::evaluateLiveness(
      record, kNanosPerSecond + (kNanosPerSecond / 2U), 1);

  // THEN: it is LIVE
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::LIVE);
}

TEST(FreshnessPolicyTest, TransitionsToStaleThenDeadAsAgeGrows) {
  // GIVEN: a matched topic with a 2 s stale and 10 s dead threshold
  const aegis::health::TopicHealthRecord record = matchedRecord(0U, 10U);

  // WHEN: liveness is evaluated at 3 s and then at 11 s
  const aegis::health::TopicLiveness atThreeSeconds =
      aegis::health::evaluateLiveness(record, 3U * kNanosPerSecond, 1);
  const aegis::health::TopicLiveness atElevenSeconds =
      aegis::health::evaluateLiveness(record, 11U * kNanosPerSecond, 1);

  // THEN: it degrades STALE then DEAD
  EXPECT_EQ(atThreeSeconds, aegis::health::TopicLiveness::STALE);
  EXPECT_EQ(atElevenSeconds, aegis::health::TopicLiveness::DEAD);
}

TEST(FreshnessPolicyTest, TreatsExactThresholdAsStillLive) {
  // GIVEN: a matched topic whose age lands exactly on the stale threshold
  const aegis::health::TopicHealthRecord record = matchedRecord(0U, 1U);

  // WHEN: liveness is evaluated at exactly 2 s
  const aegis::health::TopicLiveness liveness =
      aegis::health::evaluateLiveness(record, 2U * kNanosPerSecond, 1);

  // THEN: the comparison is strictly greater-than, so it is still LIVE
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::LIVE);
}

TEST(FreshnessPolicyTest, TreatsDiscoveryOnlyRowsAsLiveWhenAnyonePublishes) {
  // GIVEN: a topic discovered on the bus that Aegis does not subscribe to
  aegis::health::TopicHealthRecord record;
  record.configured = false;

  // WHEN: liveness is evaluated with and without a discovered writer
  const aegis::health::TopicLiveness withWriter =
      aegis::health::evaluateLiveness(record, kNanosPerSecond, 2);
  const aegis::health::TopicLiveness withoutWriter =
      aegis::health::evaluateLiveness(record, kNanosPerSecond, 0);

  // THEN: age is meaningless for these rows, only presence counts
  EXPECT_EQ(withWriter, aegis::health::TopicLiveness::LIVE);
  EXPECT_EQ(withoutWriter, aegis::health::TopicLiveness::NO_WRITERS);
}

TEST(FreshnessPolicyTest, PreservesUnsupportedType) {
  // GIVEN: a topic whose UMAA type is not in the compiled catalog
  aegis::health::TopicHealthRecord record = matchedRecord(0U, 0U);
  record.liveness = aegis::health::TopicLiveness::UNSUPPORTED_TYPE;

  // WHEN: liveness is evaluated
  const aegis::health::TopicLiveness liveness =
      aegis::health::evaluateLiveness(record, kNanosPerSecond, 0);

  // THEN: it stays UNSUPPORTED_TYPE so the operator sees why it is empty,
  // rather than it masquerading as a dead topic
  EXPECT_EQ(liveness, aegis::health::TopicLiveness::UNSUPPORTED_TYPE);
}

TEST(FreshnessPolicyTest, ReportsNegativeAgeBeforeAnySample) {
  // GIVEN: a record with no sample yet
  const aegis::health::TopicHealthRecord record = matchedRecord(0U, 0U);

  // WHEN: its age is computed
  const aegis::core::flt64_t age =
      aegis::health::ageSeconds(record, 5U * kNanosPerSecond);

  // THEN: it is negative, which the serializer maps to an omitted field
  EXPECT_LT(age, 0.0);
}

TEST(FreshnessPolicyTest, ClampsAgeWhenTheClockRunsBackwards) {
  // GIVEN: a record stamped later than the supplied "now"
  const aegis::health::TopicHealthRecord record =
      matchedRecord(10U * kNanosPerSecond, 1U);

  // WHEN: age is computed against an earlier instant
  const aegis::core::flt64_t age =
      aegis::health::ageSeconds(record, 5U * kNanosPerSecond);

  // THEN: it clamps to zero rather than underflowing the unsigned subtraction
  EXPECT_DOUBLE_EQ(age, 0.0);
}
