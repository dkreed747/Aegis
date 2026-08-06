#include <gtest/gtest.h>

#include <chrono>
#include <dds/dds.hpp>
#include <memory>
#include <vector>

#include "UMAA/SA/SpeedStatus/SpeedReportType.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/state/StateStore.hpp"
#include "aegis/test/DomainIdAllocator.hpp"
#include "aegis/test/WaitFor.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"
#include "aegis/umaa/UmaaTypeCatalog.hpp"

using SpeedReport = UMAA::SA::SpeedStatus::SpeedReportType;

static aegis::config::TopicSpec makeSpec(const char* id, const char* typeName) {
  aegis::config::TopicSpec spec;
  spec.id = id;
  spec.typeName = typeName;
  spec.staleAfterS = 0.5;
  spec.deadAfterS = 10.0;
  return spec;
}

class UmaaTypeCatalogDdsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    domainId_ = aegis::test::allocateDomainId();
    clock_ = std::make_shared<aegis::core::SteadyMonotonicClock>();
    store_ = std::make_shared<aegis::state::StateStore>(clock_);
    registry_ = std::make_shared<aegis::health::HealthRegistry>();
    dispatcher_ = std::make_unique<aegis::core::SampleDispatcher>(clock_, std::chrono::milliseconds(20));
    participant_ = std::make_unique<aegis::dds::DdsParticipant>(domainId_);

    context_.participant = participant_.get();
    context_.dispatcher = dispatcher_.get();
    context_.clock = clock_;
    context_.sink = store_;
    context_.healthRegistry = registry_.get();
  }

  void TearDown() override {
    // Unconditional: an early ASSERT return must not leave the dispatcher
    // draining a destroyed runtime.
    dispatcher_->stop();
    for (auto it = runtimes_.rbegin(); it != runtimes_.rend(); ++it) {
      (*it)->stop();
    }
  }

  int32_t domainId_ = 0;
  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock_;
  std::shared_ptr<aegis::state::StateStore> store_;
  std::shared_ptr<aegis::health::HealthRegistry> registry_;
  std::unique_ptr<aegis::core::SampleDispatcher> dispatcher_;
  std::unique_ptr<aegis::dds::DdsParticipant> participant_;
  aegis::umaa::ReaderContext context_;
  std::vector<std::unique_ptr<aegis::umaa::ITopicRuntime>> runtimes_;
};

TEST_F(UmaaTypeCatalogDdsTest, CreatesAndTearsDownEverySupportedRuntime) {
  // GIVEN: specs for all five supported types. Topic names must be the real
  // UMAA constants (the catalog binds typed readers), so this test cannot use
  // uniqueTopicName -- the random domain id is the isolation here.
  runtimes_.push_back(aegis::umaa::createTopicRuntime(
      makeSpec("GlobalPose", "UMAA::SA::GlobalPoseStatus::GlobalPoseReportType"), context_));
  runtimes_.push_back(
      aegis::umaa::createTopicRuntime(makeSpec("Speed", "UMAA::SA::SpeedStatus::SpeedReportType"), context_));
  runtimes_.push_back(
      aegis::umaa::createTopicRuntime(makeSpec("Velocity", "UMAA::SA::VelocityStatus::VelocityReportType"), context_));
  runtimes_.push_back(
      aegis::umaa::createTopicRuntime(makeSpec("SASStatus", "UMAA::SEM::SASStatus::SASStatusReportType"), context_));
  runtimes_.push_back(
      aegis::umaa::createTopicRuntime(makeSpec("SASConfig", "UMAA::SEM::SASConfig::SASConfigReportType"), context_));

  // WHEN: they start
  for (std::unique_ptr<aegis::umaa::ITopicRuntime>& runtime : runtimes_) {
    ASSERT_NE(runtime, nullptr);
    runtime->start();
  }
  dispatcher_->start();

  // THEN: the health registry has one live row per topic
  const std::vector<aegis::health::TopicHealthRecord> records = registry_->snapshotAll(clock_->nowNanos());
  EXPECT_EQ(records.size(), 5U);
}

TEST_F(UmaaTypeCatalogDdsTest, DeliversASpeedSampleIntoTheStore) {
  // GIVEN: a running Speed runtime and a matching writer
  runtimes_.push_back(
      aegis::umaa::createTopicRuntime(makeSpec("Speed", "UMAA::SA::SpeedStatus::SpeedReportType"), context_));
  ASSERT_NE(runtimes_.front(), nullptr);
  runtimes_.front()->start();
  dispatcher_->start();

  // The writer lives on its OWN participant, like the real simulator: sharing
  // the monitor's participant would mean a second Topic object with the same
  // name on one participant, which is not how any real publisher arrives.
  ::dds::domain::DomainParticipant remote(domainId_);
  ::dds::pub::Publisher publisher(remote);
  ::dds::topic::Topic<SpeedReport> topic(remote, UMAA::SA::SpeedStatus::SpeedReportTypeTopic);
  ::dds::pub::DataWriter<SpeedReport> writer(publisher, topic, aegis::dds::compatibleWriterQos());

  SpeedReport report;
  report.speedOverGround(3.25);
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(1754400000LL);
  report.timeStamp(stamp);
  std::array<uint8_t, 16> id{};
  id[0] = 0x42U;
  ::UMAA::Common::IdentifierType source;
  source.id(id);
  report.source(source);

  // WHEN: the sample is published
  writer.write(report);

  // THEN: it flows listener -> dispatch -> decoder -> store, and the sog
  // channel ring receives it
  const aegis::state::VehicleId vehicle(aegis::umaa::toGuid(id));
  const bool arrived = aegis::test::waitFor(
      [&]() { return store_->channelStore()->lastSequence(vehicle, aegis::state::channel::kSog) >= 1U; });
  EXPECT_TRUE(arrived) << "speed sample never reached the channel store";
}
