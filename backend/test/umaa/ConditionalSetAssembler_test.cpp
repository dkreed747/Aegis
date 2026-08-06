#include "aegis/umaa/ConditionalSetAssembler.hpp"

#include <gtest/gtest.h>

#include <array>

using SetElement = UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement;
using Report = UMAA::MM::ConditionalReport::ConditionalReportType;

static std::array<uint8_t, 16> guidWith(uint8_t last) {
  std::array<uint8_t, 16> guid{};
  guid[15] = last;
  return guid;
}

static ::UMAA::Common::Measurement::DateTime at(int64_t seconds) {
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(seconds);
  return stamp;
}

static SetElement makeElement(uint8_t elementLast, uint8_t specLast, const char* name, int64_t seconds) {
  ::UMAA::MM::Conditional::ConditionalType conditional;
  conditional.conditionalID(guidWith(elementLast));
  conditional.name(name);
  conditional.specializationID(guidWith(specLast));
  conditional.specializationTimestamp(at(seconds));
  conditional.specializationTopic("UMAA::MM::Conditional::WaterZoneConditionalType");
  SetElement element;
  element.element(conditional);
  element.setID(guidWith(0x01U));
  element.elementID(guidWith(elementLast));
  element.elementTimestamp(at(seconds));
  return element;
}

static Report makeReport(int32_t size, int64_t seconds, uint8_t updateElementLast) {
  ::UMAA::Common::LargeSetMetadata metadata;
  metadata.setID(guidWith(0x01U));
  metadata.updateElementID(guidWith(updateElementLast));
  metadata.updateElementTimestamp(at(seconds));
  metadata.size(size);
  Report report;
  report.conditionalsSetMetadata(metadata);
  report.timeStamp(at(seconds));
  return report;
}

TEST(ConditionalSetAssemblerTest, ElementBeforeReportAssembles) {
  // GIVEN: both elements arrive BEFORE any report -- the NORMAL case under
  // TRANSIENT_LOCAL, where the element topic replays first
  aegis::umaa::ConditionalSetAssembler assembler;
  assembler.receiveElement(makeElement(0x10U, 0x20U, "OpArea Alpha", 100));
  assembler.receiveElement(makeElement(0x11U, 0x21U, "No-Go Bravo", 100));

  // WHEN: the report lands
  const std::optional<std::vector<aegis::umaa::ConditionalRef>> refs = assembler.applyReport(makeReport(2, 100, 0x11U));

  // THEN: the set is VALID and both refs come out with their join keys
  ASSERT_TRUE(refs.has_value());
  ASSERT_EQ(refs.value().size(), 2U);
  bool sawAlpha = false;
  for (const aegis::umaa::ConditionalRef& ref : refs.value()) {
    if (ref.name == "OpArea Alpha") {
      sawAlpha = true;
      EXPECT_EQ(ref.specializationTopic, "UMAA::MM::Conditional::WaterZoneConditionalType");
      EXPECT_EQ(ref.specializationId.toString().substr(34), "20");
    }
  }
  EXPECT_TRUE(sawAlpha);
}

TEST(ConditionalSetAssemblerTest, PartialSetReturnsNulloptNeverHalfASet) {
  // GIVEN: metadata claiming two elements while only one has arrived
  aegis::umaa::ConditionalSetAssembler assembler;
  assembler.receiveElement(makeElement(0x10U, 0x20U, "OpArea Alpha", 100));

  // WHEN: the report lands early
  const std::optional<std::vector<aegis::umaa::ConditionalRef>> refs = assembler.applyReport(makeReport(2, 100, 0x11U));

  // THEN: nullopt -- the caller keeps last-good rather than publishing a
  // half-assembled collection
  EXPECT_FALSE(refs.has_value());
}

TEST(ConditionalSetAssemblerTest, LateElementCompletesTheSet) {
  // GIVEN: a report that arrived before its second element
  aegis::umaa::ConditionalSetAssembler assembler;
  assembler.receiveElement(makeElement(0x10U, 0x20U, "OpArea Alpha", 100));
  EXPECT_FALSE(assembler.applyReport(makeReport(2, 100, 0x11U)).has_value());

  // WHEN: the missing element arrives and the report is retried
  assembler.receiveElement(makeElement(0x11U, 0x21U, "No-Go Bravo", 100));
  const std::optional<std::vector<aegis::umaa::ConditionalRef>> refs = assembler.applyReport(makeReport(2, 100, 0x11U));

  // THEN: the set completes
  ASSERT_TRUE(refs.has_value());
  EXPECT_EQ(refs.value().size(), 2U);
}

TEST(ConditionalSetAssemblerTest, DisposeShrinksTheSet) {
  // GIVEN: a valid 2-element set
  aegis::umaa::ConditionalSetAssembler assembler;
  const SetElement alpha = makeElement(0x10U, 0x20U, "OpArea Alpha", 100);
  const SetElement bravo = makeElement(0x11U, 0x21U, "No-Go Bravo", 100);
  assembler.receiveElement(alpha);
  assembler.receiveElement(bravo);
  ASSERT_TRUE(assembler.applyReport(makeReport(2, 100, 0x11U)).has_value());

  // WHEN: one element is disposed and newer metadata says size 1
  assembler.disposeElement(bravo);
  const std::optional<std::vector<aegis::umaa::ConditionalRef>> refs = assembler.applyReport(makeReport(1, 200, 0x10U));

  // THEN: the survivor remains
  ASSERT_TRUE(refs.has_value());
  ASSERT_EQ(refs.value().size(), 1U);
  EXPECT_EQ(refs.value().front().name, "OpArea Alpha");
}

TEST(ConditionalSetAssemblerTest, EmptySetIsValidAndEmpty) {
  // GIVEN: a report declaring zero conditionals
  aegis::umaa::ConditionalSetAssembler assembler;

  // WHEN: it is applied
  const std::optional<std::vector<aegis::umaa::ConditionalRef>> refs = assembler.applyReport(makeReport(0, 100, 0x00U));

  // THEN: engaged and empty -- "no zones" is a valid answer, distinct from
  // "not assembled yet"
  ASSERT_TRUE(refs.has_value());
  EXPECT_TRUE(refs.value().empty());
}
