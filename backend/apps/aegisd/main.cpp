#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "UMAA/SA/GlobalPoseStatus/GlobalPoseReportType.hpp"
#include "aegis/config/ConfigLoader.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/dds/QosCatalog.hpp"
#include "aegis/health/TopicHealthRecorder.hpp"
#include "aegis/http/HealthCheck.hpp"
#include "aegis/http/HttpServer.hpp"
#include "aegis/state/StateStore.hpp"
#include "aegis/umaa/GlobalPoseDecoder.hpp"

using PoseType = UMAA::SA::GlobalPoseStatus::GlobalPoseReportType;

static std::atomic<bool> g_running{true};

static void handleSignal(int signal) {
  static_cast<void>(signal);
  g_running.store(false);
}

static std::string argValue(int argc, char** argv, const std::string& flag, const std::string& fallback) {
  for (int i = 1; i < (argc - 1); ++i) {
    if (flag == argv[i]) {
      return std::string(argv[i + 1]);
    }
  }
  return fallback;
}

static bool hasFlag(int argc, char** argv, const std::string& flag) {
  for (int i = 1; i < argc; ++i) {
    if (flag == argv[i]) {
      return true;
    }
  }
  return false;
}

//! \brief Lenient load for paths that only need a port: flag and environment
//! resolution still apply, but a broken file falls back to defaults instead of
//! failing, because --healthcheck must probe the server even when the config
//! on disk is mid-edit.
static aegis::config::AegisConfig loadConfigLeniently(const std::string& configFlag) {
  const std::string path = aegis::config::resolveConfigPath(configFlag);
  if (path.empty()) {
    return aegis::config::AegisConfig();
  }
  const aegis::config::LoadResult result = aegis::config::loadConfigFile(path);
  if (result.config.has_value()) {
    return result.config.value();
  }
  return aegis::config::AegisConfig();
}

static const aegis::config::TopicSpec* findTopicByType(const aegis::config::AegisConfig& config,
                                                       const std::string& typeName) {
  for (const aegis::config::TopicSpec& topic : config.topics) {
    if (topic.typeName == typeName) {
      return &topic;
    }
  }
  return nullptr;
}

int main(int argc, char** argv) {
  if (hasFlag(argc, argv, "--version")) {
    std::cout << "aegisd 0.1.0" << std::endl;
    return 0;
  }
  const std::string configFlag = argValue(argc, argv, "--config", "");

  if (hasFlag(argc, argv, "--healthcheck")) {
    // The container HEALTHCHECK runs the binary itself, so the runtime image
    // needs no curl. Probe loopback rather than the bind address: the server
    // may be bound to 0.0.0.0, which is not a connectable destination.
    const aegis::config::AegisConfig lenient = loadConfigLeniently(configFlag);
    const int32_t port =
        static_cast<int32_t>(std::atoi(argValue(argc, argv, "--port", std::to_string(lenient.api.port)).c_str()));
    const bool healthy = aegis::http::checkHealth("127.0.0.1", port, 3);
    std::cout << (healthy ? "ok" : "unhealthy") << std::endl;
    return healthy ? 0 : 1;
  }

  const std::string configPath = aegis::config::resolveConfigPath(configFlag);
  aegis::config::AegisConfig config;
  if (configPath.empty()) {
    std::cerr << "aegisd: no config file found (looked at --config, AEGIS_CONFIG, ./config/aegis.yml, "
              << "<install>/share/aegis/config); running on built-in defaults" << std::endl;
  } else {
    const aegis::config::LoadResult result = aegis::config::loadConfigFile(configPath);
    for (const std::string& warning : result.warnings) {
      std::cerr << "aegisd: config warning: " << warning << std::endl;
    }
    if (!result.errors.empty()) {
      for (const std::string& error : result.errors) {
        std::cerr << "aegisd: config error: " << error << std::endl;
      }
      std::cerr << "aegisd: refusing to start on a broken config (" << configPath << ")" << std::endl;
      return 1;
    }
    config = result.config.value();
    std::cout << "aegisd using config " << configPath << std::endl;
  }

  if (hasFlag(argc, argv, "--bind")) {
    config.api.bind = argValue(argc, argv, "--bind", config.api.bind);
  }
  if (hasFlag(argc, argv, "--port")) {
    config.api.port = static_cast<int32_t>(std::atoi(argValue(argc, argv, "--port", "").c_str()));
  }
  if (hasFlag(argc, argv, "--domain")) {
    config.domainId = static_cast<int32_t>(std::atoi(argValue(argc, argv, "--domain", "").c_str()));
  }
  const std::string webRoot = argValue(argc, argv, "--www", "");

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock = std::make_shared<aegis::core::SteadyMonotonicClock>();
  std::shared_ptr<aegis::state::StateStore> store = std::make_shared<aegis::state::StateStore>(clock);

  // Safe before the dispatcher starts: nothing else touches the store yet.
  for (const aegis::config::VehicleAlias& alias : config.vehicles) {
    store->setDisplayName(aegis::state::VehicleId(alias.guid), alias.name);
  }

  // TODO(aegis-#3): M2 replaces this hardcoded GlobalPose wiring with the
  // UmaaTypeCatalog driving every entry of config.topics.
  const aegis::config::TopicSpec* poseSpec =
      findTopicByType(config, UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic);
  const std::string poseChannelId = (poseSpec != nullptr) ? poseSpec->id : "GlobalPose";
  const aegis::core::flt64_t poseStaleS = (poseSpec != nullptr) ? poseSpec->staleAfterS : 0.5;
  const aegis::core::flt64_t poseDeadS = (poseSpec != nullptr) ? poseSpec->deadAfterS : 10.0;

  std::shared_ptr<aegis::health::TopicHealthRecorder> poseHealth = std::make_shared<aegis::health::TopicHealthRecorder>(
      poseChannelId, UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic, "GlobalPoseReportType", poseStaleS,
      poseDeadS);

  store->setHealthProvider([poseHealth, clock]() -> std::vector<aegis::health::TopicHealthRecord> {
    std::vector<aegis::health::TopicHealthRecord> records;
    records.push_back(poseHealth->snapshot(clock->nowNanos(), 0));
    return records;
  });

  aegis::core::SampleDispatcher dispatcher(clock, std::chrono::milliseconds(config.dispatch.tickMs));
  dispatcher.setTickHandler([store](uint64_t nowNs) { store->flush(nowNs); });

  aegis::dds::DdsParticipant participant(config.domainId);
  const aegis::umaa::GlobalPoseDecoder decoder;

  aegis::dds::ListeningReader<PoseType> poseReader(
      participant.participant(), participant.subscriber(), UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic,
      poseChannelId, aegis::dds::monitorReaderQos(), poseHealth, clock, &dispatcher,
      [store, decoder](const PoseType& sample, const aegis::core::SampleMeta& meta) {
        decoder(sample, meta, store.get());
      });

  poseReader.start();
  dispatcher.start();

  aegis::http::HttpServerConfig httpConfig;
  httpConfig.bindAddress = config.api.bind;
  httpConfig.port = config.api.port;
  httpConfig.tickHz = config.api.publishHz;
  httpConfig.heartbeatMs = config.api.heartbeatMs;
  httpConfig.maxSessions = config.api.maxSessions;
  httpConfig.webRoot = webRoot;

  aegis::http::HttpServer server(httpConfig, [store] { return store->snapshot(); });

  // Bind before serving so a port conflict is a startup failure with a clear
  // message, not a silently dead server behind a daemon that looks healthy.
  if (server.bindToPort() < 0) {
    std::cerr << "aegisd: failed to bind " << config.api.bind << ":" << config.api.port << std::endl;
    dispatcher.stop();
    poseReader.stop();
    return 1;
  }

  std::thread httpThread([&server] { server.serve(); });

  std::cout << "aegisd listening on http://" << config.api.bind << ":" << config.api.port << "  (DDS domain "
            << config.domainId << ")" << std::endl;

  while (g_running.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::cout << "aegisd shutting down" << std::endl;
  server.stop();
  if (httpThread.joinable()) {
    httpThread.join();
  }
  dispatcher.stop();
  poseReader.stop();
  return 0;
}
