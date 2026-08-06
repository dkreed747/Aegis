#ifndef AEGIS_CONFIG_AEGISCONFIG_HPP_
#define AEGIS_CONFIG_AEGISCONFIG_HPP_

#include <cstdint>
#include <string>
#include <vector>

#include "aegis/core/Guid.hpp"
#include "aegis/core/Types.hpp"

namespace aegis::config {

//! \brief One companion reader of a topic (large-collection element streams).
struct CompanionSpec {
  std::string id;
  std::string role;  // "set_element" | "list_element"
  std::string typeName;
  bool lateJoin = true;
};

struct TopicSpec {
  std::string id;
  std::string typeName;
  core::flt64_t staleAfterS = 2.0;
  core::flt64_t deadAfterS = 10.0;
  bool lateJoin = false;
  std::vector<CompanionSpec> companions;
};

struct DispatchConfig {
  //! Drain/flush cadence. Defaults to 1000 / api.publishHz when the file
  //! does not override it, so the SSE tick rate has one source of truth.
  int32_t tickMs = 50;
};

struct ApiConfig {
  std::string bind = "127.0.0.1";
  int32_t port = 8420;
  int32_t publishHz = 20;
  int32_t maxSessions = 32;
  int32_t heartbeatMs = 10000;
};

struct DiscoveryConfig {
  bool enabled = true;
  bool participants = false;
  bool reportUnconfiguredTopics = true;
};

struct HealthConfig {
  core::flt64_t defaultStaleAfterS = 2.0;
  core::flt64_t defaultDeadAfterS = 10.0;
  DiscoveryConfig discovery;
};

struct ChannelsConfig {
  uint32_t defaultCapacity = 3600;
  int64_t derivedMaxSkewMs = 100;
};

struct SpecializationsConfig {
  bool autoSubscribe = true;
  core::flt64_t staleAfterS = 30.0;
};

struct VehicleAlias {
  core::Guid guid;
  std::string name;
};

//! \brief The validated model of config/aegis.yml. Every field has a usable
//! default; the loader only fails on values that are present and wrong.
struct AegisConfig {
  int32_t domainId = 0;
  DispatchConfig dispatch;
  ApiConfig api;
  HealthConfig health;
  ChannelsConfig channels;
  SpecializationsConfig specializations;
  std::vector<VehicleAlias> vehicles;
  std::vector<TopicSpec> topics;
};

}  // namespace aegis::config

#endif  // AEGIS_CONFIG_AEGISCONFIG_HPP_
