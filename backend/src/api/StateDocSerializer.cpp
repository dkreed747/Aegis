#include "aegis/api/StateDocSerializer.hpp"

#include "aegis/api/SnapshotSerializer.hpp"

static const uint8_t kDegreesPrecision = 7U;
static const uint8_t kMetersPrecision = 2U;
static const uint8_t kAnglePrecision = 2U;
static const int64_t kNanosPerMilli = 1000000LL;

static int64_t ageMillis(const aegis::state::MonitorSnapshot& snapshot, uint64_t receptionMonotonicNs) {
  if (snapshot.monotonicNs <= receptionMonotonicNs) {
    return 0;
  }
  return static_cast<int64_t>((snapshot.monotonicNs - receptionMonotonicNs) / static_cast<uint64_t>(kNanosPerMilli));
}

static const char* elevationRefWord(aegis::state::ElevationRef ref) {
  switch (ref) {
    case aegis::state::ElevationRef::DEPTH:
      return "DEPTH";
    case aegis::state::ElevationRef::AGL:
      return "AGL";
    case aegis::state::ElevationRef::ASF:
      return "ASF";
    case aegis::state::ElevationRef::GEODETIC:
      return "GEODETIC";
    case aegis::state::ElevationRef::MSL:
      return "MSL";
  }
  return "DEPTH";
}

static void writeGeoPair(aegis::core::JsonWriter* writer, const aegis::state::GeoPoint& point) {
  writer->beginArray();
  writer->writeNumber(point.latDeg, kDegreesPrecision);
  writer->writeNumber(point.lonDeg, kDegreesPrecision);
  writer->endArray();
}

static void writeElevation(aegis::core::JsonWriter* writer, const char* key,
                           const std::optional<aegis::state::Elevation>& elevation) {
  if (!elevation.has_value()) {
    return;
  }
  writer->key(key);
  writer->beginObject();
  writer->key("value");
  writer->writeNumber(elevation.value().meters, kMetersPrecision);
  writer->key("ref");
  writer->writeString(elevationRefWord(elevation.value().ref));
  writer->endObject();
}

static void writeShape(aegis::core::JsonWriter* writer, const aegis::state::FeatureShape& shape) {
  writer->beginObject();
  writer->key("type");
  switch (shape.kind) {
    case aegis::state::ShapeKind::POLYGON:
      writer->writeString("polygon");
      break;
    case aegis::state::ShapeKind::POLYLINE:
      writer->writeString("polyline");
      break;
    case aegis::state::ShapeKind::ELLIPSE:
      writer->writeString("ellipse");
      break;
    case aegis::state::ShapeKind::POINT:
      writer->writeString("point");
      break;
  }
  if ((shape.kind == aegis::state::ShapeKind::POLYGON) || (shape.kind == aegis::state::ShapeKind::POLYLINE)) {
    writer->key("points");
    writer->beginArray();
    for (const aegis::state::GeoPoint& point : shape.points) {
      writeGeoPair(writer, point);
    }
    writer->endArray();
    if (shape.kind == aegis::state::ShapeKind::POLYGON) {
      writer->key("lineKind");
      writer->writeString(shape.lineKind.empty() ? "GREAT_CIRCLE" : shape.lineKind);
    }
  }
  if (shape.kind == aegis::state::ShapeKind::ELLIPSE) {
    writer->key("center");
    writeGeoPair(writer, shape.center);
    writer->key("directionDeg");
    writer->writeNumber(shape.directionDeg, kAnglePrecision);
    writer->key("semiMajorM");
    writer->writeNumber(shape.semiMajorM, kMetersPrecision);
    writer->key("semiMinorM");
    writer->writeNumber(shape.semiMinorM, kMetersPrecision);
  }
  if (shape.kind == aegis::state::ShapeKind::POINT) {
    writer->key("position");
    writeGeoPair(writer, shape.center);
    if (!shape.label.empty()) {
      writer->key("label");
      writer->writeString(shape.label);
    }
    if (shape.radiusM.has_value()) {
      writer->key("radiusM");
      writer->writeNumber(shape.radiusM.value(), kMetersPrecision);
    }
  }
  writer->endObject();
}

static void writeFeature(aegis::core::JsonWriter* writer, const aegis::state::RenderableFeature& feature) {
  writer->beginObject();
  writer->key("id");
  writer->writeString(feature.id);
  writer->key("kindId");
  writer->writeString(feature.kindId);
  writer->key("specializationTopic");
  writer->writeString(feature.specializationTopic);
  writer->key("label");
  writer->writeString(feature.label);
  writer->key("styleHint");
  writer->writeString(feature.styleHint);
  writer->key("decoded");
  writer->writeBool(feature.decoded);
  writer->key("shapes");
  writer->beginArray();
  for (const aegis::state::FeatureShape& shape : feature.shapes) {
    writeShape(writer, shape);
  }
  writer->endArray();
  writeElevation(writer, "ceiling", feature.ceiling);
  writeElevation(writer, "floor", feature.floor);
  writer->key("details");
  writer->beginArray();
  for (const std::pair<std::string, std::string>& row : feature.details) {
    writer->beginArray();
    writer->writeString(row.first);
    writer->writeString(row.second);
    writer->endArray();
  }
  writer->endArray();
  writer->endObject();
}

static void writeObjective(aegis::core::JsonWriter* writer, const aegis::state::MonitorSnapshot& snapshot,
                           const aegis::state::ObjectiveState& objective) {
  writer->beginObject();
  writer->key("missionId");
  writer->writeString(objective.missionId.toString());
  writer->key("objectiveId");
  writer->writeString(objective.objectiveId.toString());
  writer->key("taskId");
  writer->writeString(objective.taskId.toString());
  writer->key("state");
  writer->writeString(objective.state);
  if (objective.name.has_value()) {
    writer->key("name");
    writer->writeString(objective.name.value());
  }
  writer->key("feedback");
  writer->writeString(objective.feedback);
  if (objective.startEpochNs.has_value()) {
    writer->key("startMs");
    writer->writeInt(objective.startEpochNs.value() / kNanosPerMilli);
  }
  if (objective.endEpochNs.has_value()) {
    writer->key("endMs");
    writer->writeInt(objective.endEpochNs.value() / kNanosPerMilli);
  }
  if (objective.specializationTopic.has_value()) {
    writer->key("specializationTopic");
    writer->writeString(objective.specializationTopic.value());
  }
  if (objective.featureId.has_value()) {
    writer->key("featureId");
    writer->writeString(objective.featureId.value());
  }
  writer->key("ageMs");
  writer->writeInt(ageMillis(snapshot, objective.receptionMonotonicNs));
  writer->endObject();
}

static bool isTerminalState(const std::string& word) {
  return (word == "COMPLETED") || (word == "CANCELED") || (word == "FAILED");
}

//! The card's single objective: latest non-terminal, preferring EXECUTING.
static const aegis::state::ObjectiveState* pickPrimary(const std::vector<aegis::state::ObjectiveState>& objectives) {
  const aegis::state::ObjectiveState* primary = nullptr;
  for (const aegis::state::ObjectiveState& objective : objectives) {
    if (isTerminalState(objective.state)) {
      continue;
    }
    if (primary == nullptr) {
      primary = &objective;
      continue;
    }
    const bool primaryExecuting = primary->state == "EXECUTING";
    const bool candidateExecuting = objective.state == "EXECUTING";
    if (candidateExecuting && !primaryExecuting) {
      primary = &objective;
    } else if ((candidateExecuting == primaryExecuting) &&
               (objective.receptionMonotonicNs > primary->receptionMonotonicNs)) {
      primary = &objective;
    }
  }
  return primary;
}

namespace aegis::api {

void writeStateContent(core::JsonWriter* writer, const state::MonitorSnapshot& snapshot,
                       const state::VehicleView& view) {
  writer->key("objective");
  const state::ObjectiveState* primary = nullptr;
  if (view.objectives != nullptr) {
    primary = pickPrimary(*view.objectives);
  }
  if (primary != nullptr) {
    writeObjective(writer, snapshot, *primary);
  } else {
    writer->writeNull();
  }

  writer->key("objectives");
  writer->beginArray();
  if (view.objectives != nullptr) {
    for (const state::ObjectiveState& objective : *view.objectives) {
      writeObjective(writer, snapshot, objective);
    }
  }
  writer->endArray();

  writer->key("features");
  writer->beginArray();
  if (view.features != nullptr) {
    for (const state::RenderableFeature& feature : *view.features) {
      writeFeature(writer, feature);
    }
  }
  writer->endArray();

  writer->key("payloads");
  writer->beginArray();
  if (view.payloads != nullptr) {
    for (const state::PayloadState& payload : *view.payloads) {
      writer->beginObject();
      writer->key("id");
      writer->writeString(payload.id);
      if (payload.nameUri.has_value()) {
        writer->key("name");
        writer->writeString(payload.nameUri.value());
      }
      writer->key("state");
      writer->writeString(payload.state);
      if (payload.autoOffMode.has_value()) {
        writer->key("autoOffMode");
        writer->writeString(payload.autoOffMode.value());
      }
      if (payload.lastStatusMonotonicNs > 0U) {
        writer->key("ageMs");
        writer->writeInt(ageMillis(snapshot, payload.lastStatusMonotonicNs));
      }
      writer->endObject();
    }
  }
  writer->endArray();
}

std::string serializeStateDoc(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("tMs");
  writer.writeInt(snapshot.generatedEpochNs / kNanosPerMilli);
  writer.key("seq");
  writer.writeUInt(snapshot.sequence);

  const auto found = snapshot.vehicleViews.find(vehicle);
  writer.key("stateSeq");
  writer.writeUInt((found != snapshot.vehicleViews.end()) ? found->second->stateSeq : 0U);
  writer.key("vehicle");
  writer.beginObject();
  writer.key("id");
  writer.writeString(vehicle.text());
  if (found != snapshot.vehicleViews.end()) {
    writer.key("name");
    writer.writeString(found->second->displayName);
  }
  writer.endObject();

  if (found != snapshot.vehicleViews.end()) {
    writeStateContent(&writer, snapshot, *found->second);
  } else {
    writer.key("objective");
    writer.writeNull();
    writer.key("objectives");
    writer.beginArray();
    writer.endArray();
    writer.key("features");
    writer.beginArray();
    writer.endArray();
    writer.key("payloads");
    writer.beginArray();
    writer.endArray();
  }
  writer.endObject();
  return out;
}

}  // namespace aegis::api
