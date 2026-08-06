#include "aegis/umaa/MissionComposer.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "aegis/test/MockStateSink.hpp"

static aegis::state::VehicleId makeVehicle() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0x7fU;
  return aegis::state::VehicleId(aegis::core::Guid(bytes));
}

static aegis::core::Guid makeGuid(uint8_t first) {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = first;
  return aegis::core::Guid(bytes);
}

static aegis::umaa::ConditionalRef makeRef(const char* name, uint8_t specFirst) {
  aegis::umaa::ConditionalRef ref;
  ref.conditionalId = makeGuid(0xe0U);
  ref.name = name;
  ref.specializationId = makeGuid(specFirst);
  ref.specializationTopic = "UMAA::MM::Conditional::WaterZoneConditionalType";
  return ref;
}

static aegis::umaa::DecodedSpecialization makeDecoded() {
  aegis::umaa::DecodedSpecialization spec;
  spec.fragment.kindId = "conditional";
  spec.fragment.specializationTopic = "UMAA::MM::Conditional::WaterZoneConditionalType";
  spec.fragment.styleHint = "keepIn";
  spec.fragment.decoded = true;
  aegis::state::FeatureShape shape;
  shape.kind = aegis::state::ShapeKind::POLYGON;
  spec.fragment.shapes.push_back(shape);
  spec.receptionMonotonicNs = 1000U;
  return spec;
}

TEST(MissionComposerTest, JoinsDecodedSpecializationsWithTheConditionalName) {
  // GIVEN: a decoded zone in the index and a conditional referencing it
  aegis::umaa::SpecializationIndex index;
  index.upsert(makeGuid(0xd5U).toString(), makeDecoded());
  aegis::umaa::MissionComposer composer(&index);
  composer.updateConditionals(makeVehicle(), {makeRef("OpArea Alpha", 0xd5U)});

  aegis::test::MockStateSink sink;
  std::vector<aegis::state::RenderableFeature> captured;
  EXPECT_CALL(sink, applyFeatures(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<1>(&captured));

  // WHEN: composition runs
  composer.compose(&sink, 2000U, 30.0);

  // THEN: the feature carries the conditional's id and NAME over the decoded
  // geometry -- the zone itself has no name field on the wire
  ASSERT_EQ(captured.size(), 1U);
  EXPECT_EQ(captured.front().label, "OpArea Alpha");
  EXPECT_TRUE(captured.front().decoded);
  EXPECT_EQ(captured.front().id, makeGuid(0xe0U).toString());
  EXPECT_EQ(captured.front().shapes.size(), 1U);
}

TEST(MissionComposerTest, UndecodedSpecializationsPassThroughVisibly) {
  // GIVEN: a conditional whose specialization is NOT in the index
  aegis::umaa::SpecializationIndex index;
  aegis::umaa::MissionComposer composer(&index);
  composer.updateConditionals(makeVehicle(), {makeRef("Mystery Zone", 0x99U)});

  aegis::test::MockStateSink sink;
  std::vector<aegis::state::RenderableFeature> captured;
  EXPECT_CALL(sink, applyFeatures(::testing::_, ::testing::_)).WillOnce(::testing::SaveArg<1>(&captured));

  // WHEN: composition runs
  composer.compose(&sink, 2000U, 30.0);

  // THEN: the entity still reaches the UI as decoded:false with its name and
  // topic string -- a console that hides what it cannot decode is worse than
  // useless to its debugging audience
  ASSERT_EQ(captured.size(), 1U);
  EXPECT_FALSE(captured.front().decoded);
  EXPECT_EQ(captured.front().label, "Mystery Zone");
  EXPECT_EQ(captured.front().specializationTopic, "UMAA::MM::Conditional::WaterZoneConditionalType");
  EXPECT_TRUE(captured.front().shapes.empty());
}

TEST(MissionComposerTest, RecomposesOnlyWhenSomethingMoved) {
  // GIVEN: one composed state
  aegis::umaa::SpecializationIndex index;
  index.upsert(makeGuid(0xd5U).toString(), makeDecoded());
  aegis::umaa::MissionComposer composer(&index);
  composer.updateConditionals(makeVehicle(), {makeRef("OpArea Alpha", 0xd5U)});

  aegis::test::MockStateSink sink;
  // THEN: the sink hears exactly TWO applies across four ticks -- one for the
  // initial state, one after the index change; quiet ticks stay quiet, which
  // is what keeps the wire's stateSeq meaningful
  EXPECT_CALL(sink, applyFeatures(::testing::_, ::testing::_)).Times(2);

  // WHEN: two quiet ticks, then an index change, then another quiet tick
  composer.compose(&sink, 2000U, 30.0);
  composer.compose(&sink, 3000U, 30.0);
  index.upsert(makeGuid(0xd5U).toString(), makeDecoded());
  composer.compose(&sink, 4000U, 30.0);
  composer.compose(&sink, 5000U, 30.0);
}

TEST(MissionComposerTest, GarbageCollectsOnlyUnreferencedStaleEntries) {
  // GIVEN: one referenced and one orphaned index entry, both old
  aegis::umaa::SpecializationIndex index;
  index.upsert(makeGuid(0xd5U).toString(), makeDecoded());
  index.upsert(makeGuid(0x66U).toString(), makeDecoded());
  aegis::umaa::MissionComposer composer(&index);
  composer.updateConditionals(makeVehicle(), {makeRef("OpArea Alpha", 0xd5U)});
  aegis::test::MockStateSink sink;
  EXPECT_CALL(sink, applyFeatures(::testing::_, ::testing::_)).Times(::testing::AtLeast(1));

  // WHEN: composition runs far past the staleness horizon
  const uint64_t muchLaterNs = 120ULL * 1000000000ULL;
  composer.compose(&sink, muchLaterNs, 30.0);

  // THEN: the orphan is evicted, the referenced entry survives -- last-good
  // must outlive a publisher restart
  EXPECT_EQ(index.size(), 1U);
  EXPECT_NE(index.find(makeGuid(0xd5U).toString()), nullptr);
}
