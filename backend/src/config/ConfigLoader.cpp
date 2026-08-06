#include "aegis/config/ConfigLoader.hpp"

#include <yaml-cpp/yaml.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace aegis::config {

struct ParseContext {
  std::vector<std::string>* errors;
  std::vector<std::string>* warnings;
};

static void addError(ParseContext* ctx, const std::string& message) { ctx->errors->push_back(message); }

static void addWarning(ParseContext* ctx, const std::string& message) { ctx->warnings->push_back(message); }

static void noteUnknownKeys(const YAML::Node& map, const std::string& path, const std::set<std::string>& known,
                            ParseContext* ctx) {
  if (!map.IsMap()) {
    return;
  }
  for (const auto& entry : map) {
    const std::string key = entry.first.as<std::string>("");
    if (known.count(key) == 0U) {
      addWarning(ctx, path + "." + key + ": unknown key, ignored");
    }
  }
}

template <typename ValueType>
static void assignScalar(const YAML::Node& parent, const char* key, const std::string& path, ValueType* out,
                         ParseContext* ctx) {
  const YAML::Node node = parent[key];
  if (!node.IsDefined() || node.IsNull()) {
    return;
  }
  try {
    *out = node.as<ValueType>();
  } catch (const YAML::Exception&) {
    addError(ctx, path + "." + key + ": invalid value");
  }
}

static void requireIntRange(int64_t value, int64_t minimum, int64_t maximum, const std::string& what,
                            ParseContext* ctx) {
  if ((value < minimum) || (value > maximum)) {
    std::ostringstream message;
    message << what << ": " << value << " outside [" << minimum << ", " << maximum << "]";
    addError(ctx, message.str());
  }
}

static void requireStaleBeforeDead(core::flt64_t staleAfterS, core::flt64_t deadAfterS, const std::string& what,
                                   ParseContext* ctx) {
  if (staleAfterS <= 0.0) {
    addError(ctx, what + ": stale_after_s must be > 0");
  }
  if (deadAfterS < staleAfterS) {
    addError(ctx, what + ": dead_after_s must be >= stale_after_s");
  }
}

static void parseApi(const YAML::Node& node, ApiConfig* api, ParseContext* ctx) {
  if (!node.IsDefined()) {
    return;
  }
  noteUnknownKeys(node, "aegis.api", {"bind", "port", "publish_hz", "max_sessions", "heartbeat_ms"}, ctx);
  assignScalar(node, "bind", "aegis.api", &api->bind, ctx);
  assignScalar(node, "port", "aegis.api", &api->port, ctx);
  assignScalar(node, "publish_hz", "aegis.api", &api->publishHz, ctx);
  assignScalar(node, "max_sessions", "aegis.api", &api->maxSessions, ctx);
  assignScalar(node, "heartbeat_ms", "aegis.api", &api->heartbeatMs, ctx);
  requireIntRange(api->port, 1, 65535, "aegis.api.port", ctx);
  requireIntRange(api->publishHz, 1, 100, "aegis.api.publish_hz", ctx);
  requireIntRange(api->maxSessions, 1, 1024, "aegis.api.max_sessions", ctx);
  requireIntRange(api->heartbeatMs, 100, 600000, "aegis.api.heartbeat_ms", ctx);
}

static void parseDispatch(const YAML::Node& node, const ApiConfig& api, DispatchConfig* dispatch, ParseContext* ctx) {
  dispatch->tickMs = 1000 / api.publishHz;
  if (!node.IsDefined()) {
    return;
  }
  noteUnknownKeys(node, "aegis.dispatch", {"tick_ms"}, ctx);
  assignScalar(node, "tick_ms", "aegis.dispatch", &dispatch->tickMs, ctx);
  requireIntRange(dispatch->tickMs, 10, 1000, "aegis.dispatch.tick_ms", ctx);
}

static void parseHealth(const YAML::Node& node, HealthConfig* health, ParseContext* ctx) {
  if (!node.IsDefined()) {
    return;
  }
  noteUnknownKeys(node, "aegis.health", {"default_stale_after_s", "default_dead_after_s", "discovery"}, ctx);
  assignScalar(node, "default_stale_after_s", "aegis.health", &health->defaultStaleAfterS, ctx);
  assignScalar(node, "default_dead_after_s", "aegis.health", &health->defaultDeadAfterS, ctx);
  requireStaleBeforeDead(health->defaultStaleAfterS, health->defaultDeadAfterS, "aegis.health", ctx);
  const YAML::Node discovery = node["discovery"];
  if (discovery.IsDefined()) {
    noteUnknownKeys(discovery, "aegis.health.discovery", {"enabled", "participants", "report_unconfigured_topics"},
                    ctx);
    assignScalar(discovery, "enabled", "aegis.health.discovery", &health->discovery.enabled, ctx);
    assignScalar(discovery, "participants", "aegis.health.discovery", &health->discovery.participants, ctx);
    assignScalar(discovery, "report_unconfigured_topics", "aegis.health.discovery",
                 &health->discovery.reportUnconfiguredTopics, ctx);
  }
}

static void parseChannels(const YAML::Node& node, ChannelsConfig* channels, ParseContext* ctx) {
  if (!node.IsDefined()) {
    return;
  }
  noteUnknownKeys(node, "aegis.channels", {"default_capacity", "derived_max_skew_ms"}, ctx);
  assignScalar(node, "default_capacity", "aegis.channels", &channels->defaultCapacity, ctx);
  assignScalar(node, "derived_max_skew_ms", "aegis.channels", &channels->derivedMaxSkewMs, ctx);
  requireIntRange(static_cast<int64_t>(channels->defaultCapacity), 2, 10000000, "aegis.channels.default_capacity", ctx);
  requireIntRange(channels->derivedMaxSkewMs, 0, 60000, "aegis.channels.derived_max_skew_ms", ctx);
}

static void parseSpecializations(const YAML::Node& node, SpecializationsConfig* specializations, ParseContext* ctx) {
  if (!node.IsDefined()) {
    return;
  }
  noteUnknownKeys(node, "aegis.specializations", {"auto_subscribe", "stale_after_s"}, ctx);
  assignScalar(node, "auto_subscribe", "aegis.specializations", &specializations->autoSubscribe, ctx);
  assignScalar(node, "stale_after_s", "aegis.specializations", &specializations->staleAfterS, ctx);
  if (specializations->staleAfterS <= 0.0) {
    addError(ctx, "aegis.specializations.stale_after_s must be > 0");
  }
}

static void parseVehicles(const YAML::Node& node, std::vector<VehicleAlias>* vehicles, ParseContext* ctx) {
  if (!node.IsDefined() || node.IsNull()) {
    return;
  }
  if (!node.IsSequence()) {
    addError(ctx, "aegis.vehicles: expected a sequence");
    return;
  }
  int32_t index = 0;
  for (const auto& entry : node) {
    const std::string path = "aegis.vehicles[" + std::to_string(index) + "]";
    ++index;
    noteUnknownKeys(entry, path, {"guid", "name"}, ctx);
    std::string guidText;
    VehicleAlias alias;
    assignScalar(entry, "guid", path, &guidText, ctx);
    assignScalar(entry, "name", path, &alias.name, ctx);
    if (guidText.empty() || alias.name.empty()) {
      addError(ctx, path + ": needs both guid and name");
      continue;
    }
    if (!core::Guid::tryParse(guidText, &alias.guid)) {
      addError(ctx, path + ".guid: not a valid GUID: " + guidText);
      continue;
    }
    vehicles->push_back(alias);
  }
}

static void parseCompanions(const YAML::Node& node, const std::string& topicPath, TopicSpec* topic, ParseContext* ctx) {
  if (!node.IsDefined()) {
    return;
  }
  if (!node.IsSequence()) {
    addError(ctx, topicPath + ".companions: expected a sequence");
    return;
  }
  int32_t index = 0;
  for (const auto& entry : node) {
    const std::string path = topicPath + ".companions[" + std::to_string(index) + "]";
    ++index;
    noteUnknownKeys(entry, path, {"id", "role", "type", "late_join"}, ctx);
    CompanionSpec companion;
    assignScalar(entry, "id", path, &companion.id, ctx);
    assignScalar(entry, "role", path, &companion.role, ctx);
    assignScalar(entry, "type", path, &companion.typeName, ctx);
    assignScalar(entry, "late_join", path, &companion.lateJoin, ctx);
    if (companion.id.empty() || companion.typeName.empty()) {
      addError(ctx, path + ": needs both id and type");
      continue;
    }
    if ((companion.role != "set_element") && (companion.role != "list_element")) {
      addError(ctx, path + ".role: must be set_element or list_element, got '" + companion.role + "'");
      continue;
    }
    topic->companions.push_back(companion);
  }
}

static void parseTopics(const YAML::Node& node, const HealthConfig& health, std::vector<TopicSpec>* topics,
                        ParseContext* ctx) {
  if (!node.IsDefined() || node.IsNull()) {
    addWarning(ctx, "aegis.topics: empty; the monitor will watch nothing");
    return;
  }
  if (!node.IsSequence()) {
    addError(ctx, "aegis.topics: expected a sequence");
    return;
  }
  std::set<std::string> seenIds;
  int32_t index = 0;
  for (const auto& entry : node) {
    const std::string path = "aegis.topics[" + std::to_string(index) + "]";
    ++index;
    noteUnknownKeys(entry, path, {"id", "type", "stale_after_s", "dead_after_s", "late_join", "companions"}, ctx);
    TopicSpec topic;
    topic.staleAfterS = health.defaultStaleAfterS;
    topic.deadAfterS = health.defaultDeadAfterS;
    assignScalar(entry, "id", path, &topic.id, ctx);
    assignScalar(entry, "type", path, &topic.typeName, ctx);
    assignScalar(entry, "stale_after_s", path, &topic.staleAfterS, ctx);
    assignScalar(entry, "dead_after_s", path, &topic.deadAfterS, ctx);
    assignScalar(entry, "late_join", path, &topic.lateJoin, ctx);
    if (topic.id.empty() || topic.typeName.empty()) {
      addError(ctx, path + ": needs both id and type");
      continue;
    }
    // The per-topic dead threshold keeps the health default unless overridden,
    // which can sit below a long custom stale value; lift it so the pair stays
    // ordered without demanding both keys in every entry.
    if (!entry["dead_after_s"].IsDefined() && (topic.deadAfterS < topic.staleAfterS)) {
      topic.deadAfterS = topic.staleAfterS * 2.0;
    }
    requireStaleBeforeDead(topic.staleAfterS, topic.deadAfterS, path, ctx);
    parseCompanions(entry["companions"], path, &topic, ctx);
    if (!seenIds.insert(topic.id).second) {
      addError(ctx, path + ".id: duplicate topic id '" + topic.id + "'");
      continue;
    }
    bool companionCollision = false;
    for (const CompanionSpec& companion : topic.companions) {
      if (!seenIds.insert(companion.id).second) {
        addError(ctx, path + ": duplicate companion id '" + companion.id + "'");
        companionCollision = true;
      }
    }
    if (!companionCollision) {
      topics->push_back(topic);
    }
  }
  if (topics->empty() && ctx->errors->empty()) {
    addWarning(ctx, "aegis.topics: empty; the monitor will watch nothing");
  }
}

LoadResult parseConfigText(const std::string& yamlText) {
  LoadResult result;
  ParseContext ctx{&result.errors, &result.warnings};

  YAML::Node document;
  try {
    document = YAML::Load(yamlText);
  } catch (const YAML::Exception& exception) {
    addError(&ctx, std::string("YAML parse failure: ") + exception.what());
    return result;
  }
  if (!document.IsMap() || !document["aegis"].IsDefined()) {
    addError(&ctx, "missing top-level 'aegis' mapping");
    return result;
  }
  noteUnknownKeys(document, "(root)", {"aegis"}, &ctx);

  const YAML::Node root = document["aegis"];
  noteUnknownKeys(root, "aegis",
                  {"domain_id", "dispatch", "api", "health", "channels", "specializations", "vehicles", "topics"},
                  &ctx);

  AegisConfig loaded;
  assignScalar(root, "domain_id", "aegis", &loaded.domainId, &ctx);
  requireIntRange(loaded.domainId, 0, 232, "aegis.domain_id", &ctx);
  parseApi(root["api"], &loaded.api, &ctx);
  parseDispatch(root["dispatch"], loaded.api, &loaded.dispatch, &ctx);
  parseHealth(root["health"], &loaded.health, &ctx);
  parseChannels(root["channels"], &loaded.channels, &ctx);
  parseSpecializations(root["specializations"], &loaded.specializations, &ctx);
  parseVehicles(root["vehicles"], &loaded.vehicles, &ctx);
  parseTopics(root["topics"], loaded.health, &loaded.topics, &ctx);

  if (result.errors.empty()) {
    result.config = std::move(loaded);
  }
  return result;
}

LoadResult loadConfigFile(const std::string& path) {
  std::ifstream stream(path);
  if (!stream.is_open()) {
    LoadResult result;
    result.errors.push_back("cannot open config file: " + path);
    return result;
  }
  std::ostringstream text;
  text << stream.rdbuf();
  return parseConfigText(text.str());
}

std::string resolveConfigPath(const std::string& flagValue) {
  namespace fs = std::filesystem;
  if (!flagValue.empty()) {
    return flagValue;
  }
  const char* environment = std::getenv("AEGIS_CONFIG");
  if ((environment != nullptr) && (environment[0] != '\0')) {
    return std::string(environment);
  }
  std::error_code errorCode;
  const fs::path local = fs::path("config") / "aegis.yml";
  if (fs::exists(local, errorCode)) {
    return local.string();
  }
  const fs::path executable = fs::read_symlink("/proc/self/exe", errorCode);
  if (!errorCode) {
    const fs::path installed = executable.parent_path().parent_path() / "share" / "aegis" / "config" / "aegis.yml";
    if (fs::exists(installed, errorCode)) {
      return installed.string();
    }
  }
  return std::string();
}

}  // namespace aegis::config
