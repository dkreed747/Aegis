#include "aegis/dds/BuiltinDiscoveryReader.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <dds/dds.hpp>
#include <memory>
#include <optional>

#include "UMAA/SA/SpeedStatus/SpeedReportType.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/test/DomainIdAllocator.hpp"
#include "aegis/test/WaitFor.hpp"

using SpeedReport = UMAA::SA::SpeedStatus::SpeedReportType;

class BuiltinDiscoveryDdsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    domainId_ = aegis::test::allocateDomainId();
    topicName_ = aegis::test::uniqueTopicName("DiscoveryProbe");
    clock_ = std::make_shared<aegis::core::SteadyMonotonicClock>();
    dispatcher_ = std::make_unique<aegis::core::SampleDispatcher>(clock_, std::chrono::milliseconds(20));
    monitorSide_ = std::make_unique<aegis::dds::DdsParticipant>(domainId_);
    reader_ = std::make_unique<aegis::dds::BuiltinDiscoveryReader>(monitorSide_.get(), dispatcher_.get(), clock_,
                                                                   &inventory_);
  }

  void TearDown() override {
    dispatcher_->stop();
    reader_->stop();
  }

  int32_t domainId_ = 0;
  std::string topicName_;
  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock_;
  std::unique_ptr<aegis::core::SampleDispatcher> dispatcher_;
  std::unique_ptr<aegis::dds::DdsParticipant> monitorSide_;
  aegis::health::DiscoveryInventory inventory_;
  std::unique_ptr<aegis::dds::BuiltinDiscoveryReader> reader_;
};

TEST_F(BuiltinDiscoveryDdsTest, SeesAWriterAppearAndDepart) {
  // GIVEN: a running discovery reader on the monitor participant
  reader_->start();
  dispatcher_->start();

  // WHEN: a second participant (another process, as far as DDS cares) creates
  // a writer on a probe topic
  std::optional<::dds::domain::DomainParticipant> remote(std::in_place, domainId_);
  std::optional<::dds::pub::Publisher> publisher(std::in_place, remote.value());
  std::optional<::dds::topic::Topic<SpeedReport>> topic(std::in_place, remote.value(), topicName_);
  std::optional<::dds::pub::DataWriter<SpeedReport>> writer(std::in_place, publisher.value(), topic.value(),
                                                            aegis::dds::compatibleWriterQos());

  // THEN: the writer shows up in the inventory
  const bool appeared = aegis::test::waitFor([&]() { return inventory_.writerCountFor(topicName_) == 1; });
  EXPECT_TRUE(appeared) << "writer never appeared in the DCPSPublication inventory";

  // WHEN: the remote side tears down completely
  writer.reset();
  topic.reset();
  publisher.reset();
  remote.reset();

  // THEN: the dispose (key-only) removes it -- a departed writer must not
  // linger as a phantom count
  const bool departed = aegis::test::waitFor([&]() { return inventory_.writerCountFor(topicName_) == 0; });
  EXPECT_TRUE(departed) << "departed writer still counted: " << inventory_.size();
}

TEST_F(BuiltinDiscoveryDdsTest, IgnoresItsOwnParticipantAndBuiltinTopics) {
  // GIVEN: a running discovery reader, and a writer on the MONITOR's own
  // participant (the monitor is view-only in production, but the filter must
  // hold regardless of what this process creates)
  reader_->start();
  dispatcher_->start();
  ::dds::pub::Publisher publisher(monitorSide_->participant());
  ::dds::topic::Topic<SpeedReport> topic(monitorSide_->participant(), topicName_);
  ::dds::pub::DataWriter<SpeedReport> writer(publisher, topic, aegis::dds::compatibleWriterQos());

  // WHEN: discovery has had time to deliver
  // THEN: nothing from our own participant lands in the inventory, and no
  // DCPS* plumbing topic ever appears
  const bool selfSeen =
      aegis::test::waitFor([&]() { return inventory_.writerCountFor(topicName_) > 0; }, std::chrono::milliseconds(500));
  EXPECT_FALSE(selfSeen) << "own-participant writer leaked into the inventory";
  for (const std::string& name : inventory_.topicNames()) {
    EXPECT_NE(name.rfind("DCPS", 0U), 0U) << "builtin plumbing leaked: " << name;
  }
}
