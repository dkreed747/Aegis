#include "aegis/api/StateDocSerializer.hpp"

#include <gtest/gtest.h>

#include <string>

static aegis::state::VehicleId makeVehicle() {
  aegis::core::Guid::Bytes bytes{};
  bytes[0] = 0x7fU;
  return aegis::state::VehicleId(aegis::core::Guid(bytes));
}

static aegis::state::RenderableFeature makeZoneFeature() {
  aegis::state::RenderableFeature feature;
  feature.id = "cond-1";
  feature.kindId = "conditional";
  feature.specializationTopic = "UMAA::MM::Conditional::WaterZoneConditionalType";
  feature.label = "ALPHA";
  feature.styleHint = "keepIn";
  feature.decoded = true;

  aegis::state::FeatureShape polygon;
  polygon.kind = aegis::state::ShapeKind::POLYGON;
  polygon.points.push_back({42.2189, -80.0651});
  polygon.points.push_back({42.2201, -80.0606});
  polygon.points.push_back({42.2214, -80.0561});
  polygon.lineKind = "GREAT_CIRCLE";
  feature.shapes.push_back(polygon);

  aegis::state::FeatureShape ellipse;
  ellipse.kind = aegis::state::ShapeKind::ELLIPSE;
  ellipse.center = {42.22, -80.06};
  ellipse.directionDeg = 45.0;
  ellipse.semiMajorM = 120.0;
  ellipse.semiMinorM = 60.0;
  feature.shapes.push_back(ellipse);

  feature.ceiling = aegis::state::Elevation{0.0, aegis::state::ElevationRef::DEPTH};
  feature.floor = aegis::state::Elevation{2.0, aegis::state::ElevationRef::ASF};
  feature.details.push_back({"zoneKind", "INSIDE"});
  return feature;
}

static aegis::state::MonitorSnapshot makeSnapshot() {
  aegis::state::MonitorSnapshot snapshot;
  snapshot.sequence = 7U;
  snapshot.generatedEpochNs = 1754408541123000000LL;
  snapshot.monotonicNs = 5000000000ULL;

  std::shared_ptr<aegis::state::VehicleView> view = std::make_shared<aegis::state::VehicleView>();
  view->vehicle = makeVehicle();
  view->displayName = "Ranger";
  view->stateSeq = 3U;

  std::vector<aegis::state::RenderableFeature> features;
  features.push_back(makeZoneFeature());

  aegis::state::RenderableFeature undecoded;
  undecoded.id = "cond-2";
  undecoded.kindId = "conditional";
  undecoded.specializationTopic = "UMAA::MM::Conditional::HeadingSectorConditionalType";
  undecoded.label = "SECTOR";
  undecoded.decoded = false;
  features.push_back(undecoded);
  view->features = std::make_shared<const std::vector<aegis::state::RenderableFeature>>(std::move(features));

  std::vector<aegis::state::ObjectiveState> objectives;
  aegis::state::ObjectiveState done;
  done.state = "COMPLETED";
  done.receptionMonotonicNs = 4000000000ULL;
  objectives.push_back(done);
  aegis::state::ObjectiveState running;
  running.state = "EXECUTING";
  running.name = "Survey Route Alpha";
  running.startEpochNs = 1754408000000000000LL;
  running.receptionMonotonicNs = 4500000000ULL;
  objectives.push_back(running);
  view->objectives = std::make_shared<const std::vector<aegis::state::ObjectiveState>>(std::move(objectives));

  std::vector<aegis::state::PayloadState> payloads;
  aegis::state::PayloadState sas;
  sas.id = "11000000-0000-0000-0000-000000000000";
  sas.nameUri = "uri://sas/hf";
  sas.state = "ACTIVE";
  sas.lastStatusMonotonicNs = 4900000000ULL;
  payloads.push_back(sas);
  view->payloads = std::make_shared<const std::vector<aegis::state::PayloadState>>(std::move(payloads));

  snapshot.vehicles.push_back(makeVehicle());
  snapshot.vehicleViews[makeVehicle()] = view;
  return snapshot;
}

TEST(StateDocSerializerTest, CarriesStateSeqAndAllFourContentBlocks) {
  // GIVEN: a populated view
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();

  // WHEN: the state document is serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, makeVehicle());

  // THEN: it carries stateSeq (the client's race discriminator) and every block
  EXPECT_NE(json.find("\"stateSeq\":3"), std::string::npos);
  EXPECT_NE(json.find("\"objective\":{"), std::string::npos);
  EXPECT_NE(json.find("\"objectives\":["), std::string::npos);
  EXPECT_NE(json.find("\"features\":["), std::string::npos);
  EXPECT_NE(json.find("\"payloads\":["), std::string::npos);
}

TEST(StateDocSerializerTest, PicksTheExecutingObjectiveAsPrimary) {
  // GIVEN: one COMPLETED and one EXECUTING objective
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();

  // WHEN: serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, makeVehicle());

  // THEN: the primary objective is the running one, terminal states never win
  const std::string::size_type primaryStart = json.find("\"objective\":{");
  const std::string::size_type primaryEnd = json.find("\"objectives\":");
  const std::string primary = json.substr(primaryStart, primaryEnd - primaryStart);
  EXPECT_NE(primary.find("\"state\":\"EXECUTING\""), std::string::npos);
  EXPECT_NE(primary.find("\"name\":\"Survey Route Alpha\""), std::string::npos);
  EXPECT_NE(primary.find("\"startMs\":1754408000000"), std::string::npos);
}

TEST(StateDocSerializerTest, WritesPolygonAndEllipseShapes) {
  // GIVEN: a feature with both shape kinds (multi-shape zones are real)
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();

  // WHEN: serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, makeVehicle());

  // THEN: both arms render with their geometry
  EXPECT_NE(json.find("\"type\":\"polygon\""), std::string::npos);
  EXPECT_NE(json.find("\"lineKind\":\"GREAT_CIRCLE\""), std::string::npos);
  EXPECT_NE(json.find("\"type\":\"ellipse\""), std::string::npos);
  EXPECT_NE(json.find("\"semiMajorM\":120"), std::string::npos);
}

TEST(StateDocSerializerTest, CarriesElevationValueAndReferenceFrame) {
  // GIVEN: a zone with a DEPTH ceiling and an ASF floor
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();

  // WHEN: serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, makeVehicle());

  // THEN: {value, ref} ships raw -- the frontend formats "0 m depth" vs
  // "2 m above floor", the backend never bakes display strings
  EXPECT_NE(json.find("\"ceiling\":{\"value\":0,\"ref\":\"DEPTH\"}"), std::string::npos);
  EXPECT_NE(json.find("\"floor\":{\"value\":2,\"ref\":\"ASF\"}"), std::string::npos);
}

TEST(StateDocSerializerTest, UndecodedSpecializationsStillReachTheWire) {
  // GIVEN: a feature for a specialization this build cannot decode
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();

  // WHEN: serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, makeVehicle());

  // THEN: it ships with decoded:false and its topic string -- a debugging
  // console that hides what it does not understand is worse than useless
  EXPECT_NE(json.find("\"decoded\":false"), std::string::npos);
  EXPECT_NE(json.find("HeadingSectorConditionalType"), std::string::npos);
}

TEST(StateDocSerializerTest, UnknownVehicleGetsAnEmptyDocumentNotAnError) {
  // GIVEN: a vehicle absent from the snapshot
  const aegis::state::MonitorSnapshot snapshot = makeSnapshot();
  aegis::core::Guid::Bytes other{};
  other[0] = 0x99U;
  const aegis::state::VehicleId unknown{aegis::core::Guid(other)};

  // WHEN: serialized
  const std::string json = aegis::api::serializeStateDoc(snapshot, unknown);

  // THEN: null objective and empty arrays, stateSeq 0
  EXPECT_NE(json.find("\"objective\":null"), std::string::npos);
  EXPECT_NE(json.find("\"features\":[]"), std::string::npos);
  EXPECT_NE(json.find("\"stateSeq\":0"), std::string::npos);
}
