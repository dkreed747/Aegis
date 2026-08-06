#include "aegis/umaa/SpecializationRegistry.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>

//! A DDS-free handler standing in for a real specialization: counts
//! activations instead of creating readers. Test apparatus is normally GMock,
//! but the registry stores the handler by unique_ptr and the test needs to
//! watch it after handoff; a counting fake shared via pointer is the simplest
//! honest shape for that.
class CountingHandler : public aegis::umaa::ISpecializationHandler {
 public:
  explicit CountingHandler(int32_t* activations) : activations_(activations) {}
  const std::string& specializationTopic() const override { return topic_; }
  void createReaders(const aegis::umaa::SpecializationContext&) override { ++(*activations_); }
  void stop() override {}

 private:
  std::string topic_ = "UMAA::MM::Conditional::WaterZoneConditionalType";
  int32_t* activations_;
};

TEST(SpecializationRegistryTest, ActivatesARegisteredTopicExactlyOnce) {
  // GIVEN: a registry with one registered handler
  int32_t activations = 0;
  aegis::umaa::SpecializationRegistry registry(aegis::umaa::SpecializationContext(), true);
  registry.registerHandler(std::make_unique<CountingHandler>(&activations));

  // WHEN: the same topic is requested three times across two pending cycles
  registry.requestSubscription("UMAA::MM::Conditional::WaterZoneConditionalType");
  registry.requestSubscription("UMAA::MM::Conditional::WaterZoneConditionalType");
  registry.processPending();
  registry.requestSubscription("UMAA::MM::Conditional::WaterZoneConditionalType");
  registry.processPending();

  // THEN: readers were created exactly once
  EXPECT_EQ(activations, 1);
  EXPECT_TRUE(registry.isActivated("UMAA::MM::Conditional::WaterZoneConditionalType"));
}

TEST(SpecializationRegistryTest, UnknownTopicsAreRecordedNotDropped) {
  // GIVEN: an empty registry
  aegis::umaa::SpecializationRegistry registry(aegis::umaa::SpecializationContext(), true);

  // WHEN: an unregistered specialization appears on the bus
  registry.requestSubscription("UMAA::MM::BaseType::SearchObjectiveType");
  registry.processPending();

  // THEN: it lands in the seen list for /api/v1/config -- the UI can say
  // "on the bus, not decoded by this build"
  const std::vector<std::string> seen = registry.seenTopics();
  ASSERT_EQ(seen.size(), 1U);
  EXPECT_EQ(seen.front(), "UMAA::MM::BaseType::SearchObjectiveType");
  EXPECT_FALSE(registry.isActivated(seen.front()));
}

TEST(SpecializationRegistryTest, AutoSubscribeOffStillRecordsButNeverActivates) {
  // GIVEN: auto_subscribe disabled in config
  int32_t activations = 0;
  aegis::umaa::SpecializationRegistry registry(aegis::umaa::SpecializationContext(), false);
  registry.registerHandler(std::make_unique<CountingHandler>(&activations));

  // WHEN: a registered topic is requested
  registry.requestSubscription("UMAA::MM::Conditional::WaterZoneConditionalType");
  registry.processPending();

  // THEN: seen, but no readers -- the operator opted out of dynamic readers
  EXPECT_EQ(activations, 0);
  EXPECT_EQ(registry.seenTopics().size(), 1U);
}
