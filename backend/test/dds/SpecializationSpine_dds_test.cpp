#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <dds/dds.hpp>
#include <memory>

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "UMAA/SO/LogReport/LogReportType.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/state/StateStore.hpp"
#include "aegis/test/DomainIdAllocator.hpp"
#include "aegis/test/WaitFor.hpp"
#include "aegis/umaa/ConditionalSetAssembler.hpp"
#include "aegis/umaa/MissionComposer.hpp"
#include "aegis/umaa/SpecializationRegistry.hpp"
#include "aegis/umaa/UmaaIdentity.hpp"
#include "aegis/umaa/UmaaTypeCatalog.hpp"
#include "aegis/umaa/WaterZoneHandler.hpp"

using PoseReport = UMAA::SA::GlobalPoseStatus::GlobalPoseReportType;
using WaterZone = UMAA::MM::Conditional::WaterZoneConditionalType;
using ConditionalElement = UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElement;
using ConditionalReport = UMAA::MM::ConditionalReport::ConditionalReportType;
using LogReport = UMAA::SO::LogReport::LogReportType;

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

static WaterZone makeZone(uint8_t specLast) {
  ::UMAA::MM::BaseType::PolygonVariantType polygon;
  ::UMAA::Common::Measurement::GeoPosition2D a;
  a.geodeticLatitude(42.22);
  a.geodeticLongitude(-80.07);
  ::UMAA::Common::Measurement::GeoPosition2D b;
  b.geodeticLatitude(42.23);
  b.geodeticLongitude(-80.06);
  ::UMAA::Common::Measurement::GeoPosition2D c;
  c.geodeticLatitude(42.21);
  c.geodeticLongitude(-80.05);
  polygon.referencePoints({a, b, c});
  ::UMAA::MM::BaseType::ShapeVariantType shape;
  shape.ShapeVariantTypeSubtypes().PolygonVariantVariant(polygon);

  ::UMAA::Common::Measurement::DepthVariantType depth;
  depth.depth(0.0);
  ::UMAA::Common::Measurement::ElevationVariantType ceiling;
  ceiling.ElevationVariantTypeSubtypes().DepthVariantVariant(depth);
  ::UMAA::Common::Measurement::AltitudeASFVariantType altitude;
  altitude.altitude(2.0);
  ::UMAA::Common::Measurement::ElevationVariantType floor;
  floor.ElevationVariantTypeSubtypes().AltitudeASFVariantVariant(altitude);

  WaterZone zone;
  zone.zoneKind(::UMAA::Common::MaritimeEnumeration::WaterZoneKindEnumModule::WaterZoneKindEnumType::INSIDE);
  zone.zone({shape});
  zone.ceiling(ceiling);
  zone.floor(floor);
  zone.specializationReferenceID(guidWith(specLast));
  zone.specializationReferenceTimestamp(at(100));
  return zone;
}

//! Requests a specialization subscription from INSIDE a drain -- exactly what
//! the ConditionalReport handler does -- which runs while the dispatcher
//! holds its drainables lock.
class SubscriptionRequester : public aegis::core::IDrainable {
 public:
  SubscriptionRequester(aegis::umaa::SpecializationRegistry* registry, std::string topic)
      : registry_(registry), topic_(std::move(topic)) {}

  std::size_t drain() override {
    if (!requested_.exchange(true)) {
      registry_->requestSubscription(topic_);
    }
    return 0U;
  }

 private:
  aegis::umaa::SpecializationRegistry* registry_;
  std::string topic_;
  std::atomic<bool> requested_{false};
};

class SpecializationSpineDdsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    domainId_ = aegis::test::allocateDomainId();
    clock_ = std::make_shared<aegis::core::SteadyMonotonicClock>();
    store_ = std::make_shared<aegis::state::StateStore>(clock_);
    healthRegistry_ = std::make_shared<aegis::health::HealthRegistry>();
    dispatcher_ = std::make_unique<aegis::core::SampleDispatcher>(clock_, std::chrono::milliseconds(20));
    participant_ = std::make_unique<aegis::dds::DdsParticipant>(domainId_);

    specializationContext_.participant = participant_.get();
    specializationContext_.dispatcher = dispatcher_.get();
    specializationContext_.clock = clock_;
    specializationContext_.healthRegistry = healthRegistry_.get();
    specializationContext_.index = &index_;
    specializationContext_.staleAfterS = 30.0;
    registry_ = std::make_shared<aegis::umaa::SpecializationRegistry>(specializationContext_, true);
    registry_->registerHandler(std::make_unique<aegis::umaa::WaterZoneHandler>());
    composer_ = std::make_shared<aegis::umaa::MissionComposer>(&index_);

    dispatcher_->setTickHandler([this](uint64_t nowNs) {
      registry_->processPending();
      composer_->compose(store_.get(), nowNs, 30.0);
      store_->flush(nowNs);
    });
  }

  void TearDown() override {
    dispatcher_->stop();
    registry_->stopAll();
    runtime_.reset();
  }

  int32_t domainId_ = 0;
  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock_;
  std::shared_ptr<aegis::state::StateStore> store_;
  std::shared_ptr<aegis::health::HealthRegistry> healthRegistry_;
  std::unique_ptr<aegis::core::SampleDispatcher> dispatcher_;
  std::unique_ptr<aegis::dds::DdsParticipant> participant_;
  aegis::umaa::SpecializationIndex index_;
  aegis::umaa::SpecializationContext specializationContext_;
  std::shared_ptr<aegis::umaa::SpecializationRegistry> registry_;
  std::shared_ptr<aegis::umaa::MissionComposer> composer_;
  std::unique_ptr<aegis::umaa::ITopicRuntime> runtime_;
};

TEST_F(SpecializationSpineDdsTest, DisposeSamplesKeepTheirKeyFields) {
  // GIVEN: a listening reader on a keyed topic. The probe type is
  // GlobalPoseReportType: creating a key-only serdata (dispose) for a type
  // corrupts LATER full-sample writes of that same type in this process
  // (observed with Cyclone 11; writer-side only, so the view-only daemon is
  // unaffected) -- so the probe uses a type no later test writes.
  std::shared_ptr<aegis::health::TopicHealthRecorder> health = std::make_shared<aegis::health::TopicHealthRecorder>(
      "Probe", aegis::test::uniqueTopicName("DisposeProbe"), "GlobalPoseReportType", 1.0, 10.0);
  std::atomic<bool> sawValid{false};
  std::atomic<bool> sawDisposeKey{false};
  aegis::dds::ListeningReader<PoseReport> reader(
      participant_->participant(), participant_->subscriber(), health->topicName(), "Probe",
      aegis::dds::monitorReaderQos(), health, clock_, dispatcher_.get(),
      [&sawValid, &sawDisposeKey](const PoseReport& sample, const aegis::core::SampleMeta& meta) {
        if (meta.validData) {
          sawValid.store(true);
        } else if (sample.source().id()[0] == 0x42U) {
          sawDisposeKey.store(true);
        }
      });
  reader.start();
  dispatcher_->start();

  ::dds::pub::Publisher publisher(participant_->participant());
  ::dds::topic::Topic<PoseReport> topic(participant_->participant(), health->topicName());
  ::dds::pub::DataWriter<PoseReport> writer(publisher, topic, aegis::dds::compatibleWriterQos());

  PoseReport report;
  report.timeStamp(at(100));
  ::UMAA::Common::IdentifierType source;
  std::array<uint8_t, 16> id{};
  id[0] = 0x42U;
  source.id(id);
  report.source(source);

  // Matching is asynchronous even in-process, and a VOLATILE reader misses
  // anything written before it matches -- so wait for the match, per the
  // no-sleeps doctrine, before writing.
  ASSERT_TRUE(aegis::test::waitFor([&]() { return health->snapshot(clock_->nowNanos(), 0).matchedWriterCount >= 1; }))
      << "reader never matched the probe writer";

  // WHEN: the instance is written, TAKEN, and only then disposed. The order
  // matters: a dispose that lands while the valid sample is still unread
  // rides that sample's instance state and no separate key-only sample is
  // generated -- so the valid sample must clear the reader history first for
  // this test to exercise the key-only path at all.
  writer.write(report);
  ASSERT_TRUE(aegis::test::waitFor([&]() { return sawValid.load(); })) << "valid sample never arrived";
  // dispose by sample, NOT via register_instance: registering an instance of
  // a type with a nested @key struct corrupts later serialization of that
  // type process-wide (observed on SpeedReportType with Cyclone 11) --
  // production code never registers instances, and neither should tests.
  writer.dispose_instance(report);

  // THEN: the handler receives the key-only sample WITH its key intact --
  // every dispose-routed cleanup in the codebase depends on this
  EXPECT_TRUE(aegis::test::waitFor([&]() { return sawDisposeKey.load(); })) << "dispose sample lost its key fields";
  reader.stop();
}

TEST_F(SpecializationSpineDdsTest, DeferredReaderCreationCannotDeadlockAndRecoversTransientLocal) {
  // GIVEN: a WaterZone published BEFORE any reader exists (TRANSIENT_LOCAL
  // retains it), and a drainable that requests the subscription from inside
  // a drain -- while the dispatcher holds its drainables lock
  ::dds::pub::Publisher publisher(participant_->participant());
  ::dds::topic::Topic<WaterZone> zoneTopic(participant_->participant(),
                                           ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);
  ::dds::pub::DataWriter<WaterZone> zoneWriter(publisher, zoneTopic, aegis::dds::compatibleWriterQos());
  zoneWriter.write(makeZone(0xd5U));

  SubscriptionRequester requester(registry_.get(), ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);
  dispatcher_->registerDrainable(&requester);
  dispatcher_->start();
  dispatcher_->signal();

  // WHEN/THEN: the tick handler activates the handler outside the drain lock
  // (a same-lock activation would deadlock and time the test out), and the
  // late-join QoS recovers the pre-published sample into the index
  EXPECT_TRUE(aegis::test::waitFor([&]() { return index_.size() >= 1U; }))
      << "specialization reader never activated or never recovered the TL sample";
  dispatcher_->unregisterDrainable(&requester);
}

TEST_F(SpecializationSpineDdsTest, ConditionalPipelineComposesDecodedFeaturesEndToEnd) {
  // GIVEN: the full ConditionalReport runtime from the catalog
  aegis::umaa::ReaderContext context;
  context.participant = participant_.get();
  context.dispatcher = dispatcher_.get();
  context.clock = clock_;
  context.sink = store_;
  context.healthRegistry = healthRegistry_.get();
  context.specializationRegistry = registry_.get();
  context.missionComposer = composer_.get();
  aegis::config::TopicSpec spec;
  spec.id = "ConditionalReport";
  spec.typeName = "UMAA::MM::ConditionalReport::ConditionalReportType";
  spec.staleAfterS = 10.0;
  spec.deadAfterS = 20.0;
  spec.lateJoin = true;
  runtime_ = aegis::umaa::createTopicRuntime(spec, context);
  ASSERT_NE(runtime_, nullptr);
  runtime_->start();
  dispatcher_->start();

  // WHEN: a mission publisher emits zone -> element -> report
  ::dds::pub::Publisher publisher(participant_->participant());
  ::dds::topic::Topic<WaterZone> zoneTopic(participant_->participant(),
                                           ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);
  ::dds::pub::DataWriter<WaterZone> zoneWriter(publisher, zoneTopic, aegis::dds::compatibleWriterQos());
  zoneWriter.write(makeZone(0xd5U));

  ::UMAA::MM::Conditional::ConditionalType conditional;
  conditional.conditionalID(guidWith(0xe7U));
  conditional.name("OpArea Test");
  conditional.specializationID(guidWith(0xd5U));
  conditional.specializationTimestamp(at(100));
  conditional.specializationTopic(::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);

  ConditionalElement element;
  element.element(conditional);
  element.setID(guidWith(0x01U));
  element.elementID(guidWith(0x10U));
  element.elementTimestamp(at(100));
  ::dds::topic::Topic<ConditionalElement> elementTopic(
      participant_->participant(), ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic);
  ::dds::pub::DataWriter<ConditionalElement> elementWriter(publisher, elementTopic, aegis::dds::compatibleWriterQos());
  elementWriter.write(element);

  ::UMAA::Common::LargeSetMetadata metadata;
  metadata.setID(guidWith(0x01U));
  metadata.updateElementID(guidWith(0x10U));
  metadata.updateElementTimestamp(at(100));
  metadata.size(1);
  ConditionalReport report;
  report.conditionalsSetMetadata(metadata);
  report.timeStamp(at(101));
  ::UMAA::Common::IdentifierType source;
  std::array<uint8_t, 16> serviceId = guidWith(0xa1U);
  std::array<uint8_t, 16> vehicleId = guidWith(0x7fU);
  source.id(serviceId);
  source.parentID(vehicleId);
  report.source(source);
  ::dds::topic::Topic<ConditionalReport> reportTopic(participant_->participant(),
                                                     ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic);
  ::dds::pub::DataWriter<ConditionalReport> reportWriter(publisher, reportTopic, aegis::dds::compatibleWriterQos());
  reportWriter.write(report);

  // THEN: the snapshot ends up carrying one DECODED keep-in feature labeled
  // by the conditional's name, on the vehicle from source.parentID
  const aegis::state::VehicleId vehicle(aegis::umaa::toGuid(vehicleId));
  const bool composed = aegis::test::waitFor([&]() {
    const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store_->snapshot();
    const auto view = snapshot->vehicleViews.find(vehicle);
    if (view == snapshot->vehicleViews.end() || (view->second->features == nullptr)) {
      return false;
    }
    const std::vector<aegis::state::RenderableFeature>& features = *view->second->features;
    return (features.size() == 1U) && features.front().decoded && (features.front().label == "OpArea Test") &&
           (features.front().styleHint == "keepIn") && !features.front().shapes.empty();
  });
  EXPECT_TRUE(composed) << "conditional pipeline never produced the decoded feature";
  runtime_->stop();
}

//! The regression guard for aegis-#11. The runtime used to drop a report whose
//! set was not assembled yet and never revisit it, so a publisher that emits its
//! conditionals once at startup -- as aegis-vehicle-sim and any real mission
//! service do -- lost the whole set whenever the report won the race against its
//! elements. That was roughly one start in three, silently: the console came up
//! with no zones drawn, which looks exactly like a mission with no constraints.
//!
//! The assembler itself was already correct and already tested
//! (ConditionalSetAssemblerTest.LateElementCompletesTheSet). Only the wiring
//! that calls it was missing, which is why unit coverage stayed green.
TEST_F(SpecializationSpineDdsTest, ReportArrivingBeforeItsElementsStillComposes) {
  // GIVEN: the full ConditionalReport runtime from the catalog
  aegis::umaa::ReaderContext context;
  context.participant = participant_.get();
  context.dispatcher = dispatcher_.get();
  context.clock = clock_;
  context.sink = store_;
  context.healthRegistry = healthRegistry_.get();
  context.specializationRegistry = registry_.get();
  context.missionComposer = composer_.get();
  aegis::config::TopicSpec spec;
  spec.id = "ConditionalReport";
  spec.typeName = "UMAA::MM::ConditionalReport::ConditionalReportType";
  spec.staleAfterS = 10.0;
  spec.deadAfterS = 20.0;
  spec.lateJoin = true;
  runtime_ = aegis::umaa::createTopicRuntime(spec, context);
  ASSERT_NE(runtime_, nullptr);
  runtime_->start();
  dispatcher_->start();

  ::dds::pub::Publisher publisher(participant_->participant());

  // WHEN: the REPORT is published and consumed first, with no elements yet
  ::UMAA::Common::LargeSetMetadata metadata;
  metadata.setID(guidWith(0x02U));
  metadata.updateElementID(guidWith(0x20U));
  metadata.updateElementTimestamp(at(200));
  metadata.size(1);
  ConditionalReport report;
  report.conditionalsSetMetadata(metadata);
  report.timeStamp(at(201));
  ::UMAA::Common::IdentifierType source;
  std::array<uint8_t, 16> serviceId = guidWith(0xa2U);
  std::array<uint8_t, 16> vehicleId = guidWith(0x7eU);
  source.id(serviceId);
  source.parentID(vehicleId);
  report.source(source);
  ::dds::topic::Topic<ConditionalReport> reportTopic(participant_->participant(),
                                                     ::UMAA::MM::ConditionalReport::ConditionalReportTypeTopic);
  ::dds::pub::DataWriter<ConditionalReport> reportWriter(publisher, reportTopic, aegis::dds::compatibleWriterQos());
  reportWriter.write(report);

  // Establish the ordering rather than assume it: the element must not be
  // written until the runtime has actually consumed the report.
  const bool reportSeen = aegis::test::waitFor([&]() {
    for (const aegis::health::TopicHealthRecord& row : healthRegistry_->snapshotAll(clock_->nowNanos())) {
      if ((row.channelId == "ConditionalReport") && (row.sampleCount > 0U)) {
        return true;
      }
    }
    return false;
  });
  ASSERT_TRUE(reportSeen) << "the report was never consumed, so the ordering under test never happened";

  // ...and only THEN do the element and its specialization payload arrive
  ::dds::topic::Topic<WaterZone> zoneTopic(participant_->participant(),
                                           ::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);
  ::dds::pub::DataWriter<WaterZone> zoneWriter(publisher, zoneTopic, aegis::dds::compatibleWriterQos());
  zoneWriter.write(makeZone(0xd6U));

  ::UMAA::MM::Conditional::ConditionalType conditional;
  conditional.conditionalID(guidWith(0xe8U));
  conditional.name("Late Element Zone");
  conditional.specializationID(guidWith(0xd6U));
  conditional.specializationTimestamp(at(200));
  conditional.specializationTopic(::UMAA::MM::Conditional::WaterZoneConditionalTypeTopic);
  ConditionalElement element;
  element.element(conditional);
  element.setID(guidWith(0x02U));
  element.elementID(guidWith(0x20U));
  element.elementTimestamp(at(200));
  ::dds::topic::Topic<ConditionalElement> elementTopic(
      participant_->participant(), ::UMAA::MM::ConditionalReport::ConditionalReportTypeConditionalsSetElementTopic);
  ::dds::pub::DataWriter<ConditionalElement> elementWriter(publisher, elementTopic, aegis::dds::compatibleWriterQos());
  elementWriter.write(element);

  // THEN: the retained report is retried and the conditional reaches the store.
  //
  // Deliberately NOT asserting decoded==true here. Whether the WaterZone payload
  // has been indexed depends on the deferred specialization reader, which is a
  // separate concern with its own test above, and waiting on it makes this case
  // flaky under load. The regression is binary: before the fix no feature
  // appeared at all, because the report was dropped and never revisited.
  const aegis::state::VehicleId vehicle(aegis::umaa::toGuid(vehicleId));
  const bool composed = aegis::test::waitFor(
      [&]() {
        const std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot = store_->snapshot();
        const auto view = snapshot->vehicleViews.find(vehicle);
        if (view == snapshot->vehicleViews.end() || (view->second->features == nullptr)) {
          return false;
        }
        const std::vector<aegis::state::RenderableFeature>& features = *view->second->features;
        return (features.size() == 1U) && (features.front().label == "Late Element Zone");
      },
      std::chrono::milliseconds(10000));
  EXPECT_TRUE(composed) << "a report that arrived before its elements was dropped and never retried";
  runtime_->stop();
}

TEST_F(SpecializationSpineDdsTest, RoutineAssemblyPathsPublishNoLogReports) {
  // GIVEN: a recorder watching the LogReport topic on this domain
  std::shared_ptr<aegis::health::TopicHealthRecorder> logHealth = std::make_shared<aegis::health::TopicHealthRecorder>(
      "LogReportWatch", ::UMAA::SO::LogReport::LogReportTypeTopic, "LogReportType", 1.0, 10.0);
  aegis::dds::ListeningReader<LogReport> logReader(
      participant_->participant(), participant_->subscriber(), ::UMAA::SO::LogReport::LogReportTypeTopic,
      "LogReportWatch", aegis::dds::monitorReaderQos(), logHealth, clock_, dispatcher_.get(), nullptr);
  logReader.start();
  dispatcher_->start();

  // WHEN: the assembler is driven through the routine warn paths -- a
  // partial set (size mismatch) and stale metadata, both of which call
  // UMAA_LOG_WARN upstream
  aegis::umaa::ConditionalSetAssembler assembler;
  ::UMAA::MM::Conditional::ConditionalType conditional;
  conditional.conditionalID(guidWith(0xe7U));
  conditional.name("Partial");
  conditional.specializationID(guidWith(0xd5U));
  conditional.specializationTimestamp(at(100));
  conditional.specializationTopic("X");
  ConditionalElement element;
  element.element(conditional);
  element.setID(guidWith(0x01U));
  element.elementID(guidWith(0x10U));
  element.elementTimestamp(at(100));
  assembler.receiveElement(element);

  ::UMAA::Common::LargeSetMetadata metadata;
  metadata.setID(guidWith(0x01U));
  metadata.updateElementID(guidWith(0x10U));
  metadata.updateElementTimestamp(at(100));
  metadata.size(2);
  ConditionalReport report;
  report.conditionalsSetMetadata(metadata);
  report.timeStamp(at(100));
  EXPECT_FALSE(assembler.applyReport(report).has_value());

  metadata.updateElementTimestamp(at(50));
  report.conditionalsSetMetadata(metadata);
  EXPECT_FALSE(assembler.applyReport(report).has_value());

  // THEN: after a discovery-sized wait, NO LogReport writer matched and no
  // sample arrived -- the PassiveLogMacros override held
  const bool logSeen = aegis::test::waitFor(
      [&]() {
        const aegis::health::TopicHealthRecord record = logHealth->snapshot(clock_->nowNanos(), 0);
        return (record.matchedWriterCount > 0) || (record.sampleCount > 0U);
      },
      std::chrono::milliseconds(700));
  EXPECT_FALSE(logSeen) << "a LogReport writer appeared: the monitor published to the bus it observes";
  logReader.stop();
}
