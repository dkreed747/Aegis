#include <gtest/gtest.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/health/TopicHealthRecorder.hpp"
#include "aegis/test/DomainIdAllocator.hpp"
#include "aegis/test/WaitFor.hpp"

using PoseType = UMAA::SA::GlobalPoseStatus::GlobalPoseReportType;

static PoseType makePose(double latitude, double longitude) {
  PoseType pose;
  UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(latitude);
  position.geodeticLongitude(longitude);
  pose.position(position);
  return pose;
}

class ListeningReaderDdsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    domainId_ = aegis::test::allocateDomainId();
    topicName_ = aegis::test::uniqueTopicName("aegis_pose");
    clock_ = std::make_shared<aegis::core::SteadyMonotonicClock>();
    health_ = std::make_shared<aegis::health::TopicHealthRecorder>(
        "GlobalPose", topicName_, "GlobalPoseReportType", 0.5, 10.0);
    dispatcher_ = std::make_unique<aegis::core::SampleDispatcher>(
        clock_, std::chrono::milliseconds(20));
  }

  void TearDown() override {
    // Unconditional: an ASSERT_* returns early, and a dispatcher still draining
    // a destroyed reader is how "pure virtual method called" happens.
    dispatcher_->stop();
  }

  int32_t domainId_ = 0;
  std::string topicName_;
  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock_;
  std::shared_ptr<aegis::health::TopicHealthRecorder> health_;
  std::unique_ptr<aegis::core::SampleDispatcher> dispatcher_;
};

TEST_F(ListeningReaderDdsTest, DeliversSamplesThroughTheDispatchThread) {
  // GIVEN: a listening reader and a matching writer on a private topic
  aegis::dds::DdsParticipant participant(domainId_);
  ::dds::pub::Publisher publisher(participant.participant());
  ::dds::topic::Topic<PoseType> writerTopic(participant.participant(),
                                            topicName_);

  std::mutex mutex;
  std::vector<double> latitudes;
  std::atomic<std::thread::id> handlerThread{std::thread::id()};

  aegis::dds::ListeningReader<PoseType> reader(
      participant.participant(), participant.subscriber(), topicName_,
      "GlobalPose", aegis::dds::monitorReaderQos(), health_, clock_,
      dispatcher_.get(),
      [&](const PoseType& sample, const aegis::core::SampleMeta& meta) {
        static_cast<void>(meta);
        handlerThread.store(std::this_thread::get_id());
        std::scoped_lock lock(mutex);
        latitudes.push_back(sample.position().geodeticLatitude());
      });

  reader.start();
  dispatcher_->start();

  ::dds::pub::DataWriter<PoseType> writer(publisher, writerTopic,
                                          aegis::dds::compatibleWriterQos());

  // WHEN: the reader has matched the writer and five samples are published
  ASSERT_TRUE(aegis::test::waitFor([&] {
    return health_->snapshot(clock_->nowNanos(), 0).matchedWriterCount > 0;
  })) << "reader never matched the writer";

  for (int32_t i = 0; i < 5; ++i) {
    writer.write(makePose(42.0 + static_cast<double>(i), -80.0));
  }

  // THEN: every sample arrives, decoded on the dispatch thread and not on a
  // Cyclone receive thread
  const bool gotAll = aegis::test::waitFor([&] {
    std::scoped_lock lock(mutex);
    return latitudes.size() == 5U;
  });
  const aegis::health::TopicHealthRecord diagnostic =
      health_->snapshot(clock_->nowNanos(), 0);
  ASSERT_TRUE(gotAll) << "did not receive all five samples"
                      << "\n  handler calls  : " << latitudes.size()
                      << "\n  sampleCount    : " << diagnostic.sampleCount
                      << "\n  droppedByQueue : "
                      << diagnostic.droppedByQueueCount
                      << "\n  readErrors     : " << diagnostic.readErrorCount
                      << "\n  matchedWriters : "
                      << diagnostic.matchedWriterCount
                      << "\n  dispatcherTicks: " << dispatcher_->tickCount();

  EXPECT_NE(handlerThread.load(), std::this_thread::get_id());
  EXPECT_TRUE(dispatcher_->isRunning());

  const aegis::health::TopicHealthRecord record =
      health_->snapshot(clock_->nowNanos(), 0);
  EXPECT_EQ(record.sampleCount, 5U);
  EXPECT_EQ(record.droppedByQueueCount, 0U);
  EXPECT_EQ(record.liveness, aegis::health::TopicLiveness::LIVE);

  dispatcher_->stop();
  reader.stop();
}

TEST_F(ListeningReaderDdsTest, ReportsNeverSeenWithNoWriter) {
  // GIVEN: a listening reader with no writer anywhere on its topic
  aegis::dds::DdsParticipant participant(domainId_);
  aegis::dds::ListeningReader<PoseType> reader(
      participant.participant(), participant.subscriber(), topicName_,
      "GlobalPose", aegis::dds::monitorReaderQos(), health_, clock_,
      dispatcher_.get(),
      [](const PoseType&, const aegis::core::SampleMeta&) {});
  reader.start();

  // WHEN: its health is sampled
  const aegis::health::TopicHealthRecord record =
      health_->snapshot(clock_->nowNanos(), 0);

  // THEN: it reads NEVER_SEEN rather than STALE, so the UI can show "--"
  EXPECT_EQ(record.matchedWriterCount, 0);
  EXPECT_EQ(record.sampleCount, 0U);
  EXPECT_EQ(record.liveness, aegis::health::TopicLiveness::NEVER_SEEN);

  reader.stop();
}

TEST_F(ListeningReaderDdsTest, SurvivesRepeatedConstructionAndTeardown) {
  // GIVEN: a live writer publishing continuously
  aegis::dds::DdsParticipant participant(domainId_);
  ::dds::pub::Publisher publisher(participant.participant());
  ::dds::topic::Topic<PoseType> writerTopic(participant.participant(),
                                            topicName_);
  ::dds::pub::DataWriter<PoseType> writer(publisher, writerTopic,
                                          aegis::dds::compatibleWriterQos());

  std::atomic<bool> publishing{true};
  std::thread producer([&] {
    while (publishing.load()) {
      writer.write(makePose(42.0, -80.0));
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });

  dispatcher_->start();

  // WHEN: readers are constructed and destroyed repeatedly against it
  //
  // This is the regression guard for a real deadlock. A same-process writer
  // delivers inline (dds_write -> deliver_locally_allinsync ->
  // dds_reader_data_available_cb), and listener() invokes on_data_available on
  // the ATTACHING thread when samples are already pending -- both while holding
  // the reader's object lock. An earlier version called take() inside
  // on_data_available and deadlocked against that lock, hanging the publishing
  // thread with it. It also proves the teardown order: detaching the listener
  // quiesces in-flight callbacks before the reader closes.
  for (int32_t i = 0; i < 50; ++i) {
    aegis::dds::ListeningReader<PoseType> reader(
        participant.participant(), participant.subscriber(), topicName_,
        "GlobalPose", aegis::dds::monitorReaderQos(), health_, clock_,
        dispatcher_.get(),
        [](const PoseType&, const aegis::core::SampleMeta&) {});
    reader.start();
    reader.drain();
    reader.stop();
  }

  // THEN: no deadlock, no crash, and no exception escapes onto a DDS thread
  publishing.store(false);
  producer.join();
  dispatcher_->stop();
  SUCCEED();
}
