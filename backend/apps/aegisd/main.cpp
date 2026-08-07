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

#include "aegis/config/ConfigLoader.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/core/SteadyMonotonicClock.hpp"
#include "aegis/dds/BuiltinDiscoveryReader.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/health/HealthRegistry.hpp"
#include "aegis/health/TopicHealthRecorder.hpp"
#include "aegis/http/HealthCheck.hpp"
#include "aegis/http/HttpServer.hpp"
#include "aegis/state/StateStore.hpp"
#include "aegis/umaa/CircleObjectiveHandler.hpp"
#include "aegis/umaa/MissionComposer.hpp"
#include "aegis/umaa/ObjectivePool.hpp"
#include "aegis/umaa/ObjectiveTracker.hpp"
#include "aegis/umaa/RouteObjectiveHandler.hpp"
#include "aegis/umaa/SpecializationRegistry.hpp"
#include "aegis/umaa/UmaaTypeCatalog.hpp"
#include "aegis/umaa/WaterZoneHandler.hpp"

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

int main(int argc, char** argv) {
  if (hasFlag(argc, argv, "--version")) {
    std::cout << "aegisd " << AEGIS_VERSION << std::endl;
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
  // --no-www runs API-only, for the split deployment where a separate console
  // container serves the SPA and reverse-proxies /api here. Without it the only
  // lever is an empty AEGIS_WEB_ROOT, since --www "" falls through to the env.
  std::string webRoot = argValue(argc, argv, "--www", "");
  if (hasFlag(argc, argv, "--no-www")) {
    webRoot.clear();
  } else if (webRoot.empty()) {
    // The container image sets AEGIS_WEB_ROOT; the flag stays for dev runs.
    const char* webRootEnv = std::getenv("AEGIS_WEB_ROOT");
    if (webRootEnv != nullptr) {
      webRoot = webRootEnv;
    }
  }
  const std::string corsOrigin = argValue(argc, argv, "--cors-origin", "");

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock = std::make_shared<aegis::core::SteadyMonotonicClock>();
  aegis::state::StateStoreConfig storeConfig;
  storeConfig.channelCapacity = config.channels.defaultCapacity;
  storeConfig.derivedMaxSkewMs = config.channels.derivedMaxSkewMs;
  std::shared_ptr<aegis::state::StateStore> store = std::make_shared<aegis::state::StateStore>(clock, storeConfig);

  // Safe before the dispatcher starts: nothing else touches the store yet.
  for (const aegis::config::VehicleAlias& alias : config.vehicles) {
    store->setDisplayName(aegis::state::VehicleId(alias.guid), alias.name);
  }

  std::shared_ptr<aegis::health::HealthRegistry> healthRegistry = std::make_shared<aegis::health::HealthRegistry>();
  std::shared_ptr<aegis::health::DiscoveryInventory> inventory = std::make_shared<aegis::health::DiscoveryInventory>();
  const bool discoveryEnabled = config.health.discovery.enabled;
  const bool reportUnconfigured = config.health.discovery.reportUnconfiguredTopics;
  store->setHealthProvider([healthRegistry, clock, inventory, discoveryEnabled, reportUnconfigured]() {
    return healthRegistry->snapshotAll(clock->nowNanos(), discoveryEnabled ? inventory.get() : nullptr,
                                       reportUnconfigured);
  });

  aegis::core::SampleDispatcher dispatcher(clock, std::chrono::milliseconds(config.dispatch.tickMs));

  aegis::dds::DdsParticipant participant(config.domainId);

  std::shared_ptr<aegis::umaa::SpecializationIndex> specializationIndex =
      std::make_shared<aegis::umaa::SpecializationIndex>();
  aegis::umaa::SpecializationContext specializationContext;
  specializationContext.participant = &participant;
  specializationContext.dispatcher = &dispatcher;
  specializationContext.clock = clock;
  specializationContext.healthRegistry = healthRegistry.get();
  specializationContext.index = specializationIndex.get();
  specializationContext.staleAfterS = config.specializations.staleAfterS;
  std::shared_ptr<aegis::umaa::SpecializationRegistry> specializationRegistry =
      std::make_shared<aegis::umaa::SpecializationRegistry>(specializationContext,
                                                            config.specializations.autoSubscribe);
  // THE extension point: one more decodable specialization = one handler
  // class + a registerHandler line below (+ a frontend registry entry).
  specializationRegistry->registerHandler(std::make_unique<aegis::umaa::WaterZoneHandler>());
  specializationRegistry->registerHandler(std::make_unique<aegis::umaa::RouteObjectiveHandler>());
  specializationRegistry->registerHandler(std::make_unique<aegis::umaa::CircleObjectiveHandler>());

  std::shared_ptr<aegis::umaa::ObjectiveTracker> objectiveTracker = std::make_shared<aegis::umaa::ObjectiveTracker>();
  std::shared_ptr<aegis::umaa::ObjectivePool> objectivePool =
      std::make_shared<aegis::umaa::ObjectivePool>(specializationRegistry.get());

  std::shared_ptr<aegis::umaa::MissionComposer> composer = std::make_shared<aegis::umaa::MissionComposer>(
      specializationIndex.get(), objectiveTracker.get(), objectivePool.get());

  const aegis::core::flt64_t specializationStaleS = config.specializations.staleAfterS;
  dispatcher.setTickHandler([store, specializationRegistry, composer, specializationStaleS](uint64_t nowNs) {
    // Order matters: pending reader creation happens OUTSIDE the drain lock,
    // composition joins whatever is decoded, then the flush publishes.
    specializationRegistry->processPending();
    composer->compose(store.get(), nowNs, specializationStaleS);
    store->flush(nowNs);
  });

  aegis::umaa::ReaderContext readerContext;
  readerContext.participant = &participant;
  readerContext.dispatcher = &dispatcher;
  readerContext.clock = clock;
  readerContext.sink = store;
  readerContext.healthRegistry = healthRegistry.get();
  readerContext.specializationRegistry = specializationRegistry.get();
  readerContext.missionComposer = composer.get();
  readerContext.objectiveTracker = objectiveTracker.get();
  readerContext.objectivePool = objectivePool.get();

  std::vector<std::unique_ptr<aegis::umaa::ITopicRuntime>> runtimes;
  for (const aegis::config::TopicSpec& spec : config.topics) {
    std::unique_ptr<aegis::umaa::ITopicRuntime> runtime = aegis::umaa::createTopicRuntime(spec, readerContext);
    if (runtime == nullptr) {
      // Visible-but-undecoded beats silently absent: the topic gets a health
      // row in UNSUPPORTED_TYPE so the UI can say why nothing arrives.
      std::shared_ptr<aegis::health::TopicHealthRecorder> recorder =
          std::make_shared<aegis::health::TopicHealthRecorder>(
              spec.id, spec.typeName, aegis::umaa::shortTypeName(spec.typeName), spec.staleAfterS, spec.deadAfterS);
      recorder->markUnsupportedType();
      healthRegistry->add(recorder);
      std::cerr << "aegisd: topic '" << spec.id << "' has no decoder in this build: " << spec.typeName << std::endl;
      continue;
    }
    runtimes.push_back(std::move(runtime));
  }

  std::unique_ptr<aegis::dds::BuiltinDiscoveryReader> discovery;
  if (discoveryEnabled) {
    discovery = std::make_unique<aegis::dds::BuiltinDiscoveryReader>(&participant, &dispatcher, clock, inventory.get());
  }

  for (std::unique_ptr<aegis::umaa::ITopicRuntime>& runtime : runtimes) {
    runtime->start();
  }
  if (discovery != nullptr) {
    discovery->start();
  }
  dispatcher.start();

  aegis::http::HttpServerConfig httpConfig;
  httpConfig.bindAddress = config.api.bind;
  httpConfig.port = config.api.port;
  httpConfig.tickHz = config.api.publishHz;
  httpConfig.heartbeatMs = config.api.heartbeatMs;
  httpConfig.maxSessions = config.api.maxSessions;
  httpConfig.webRoot = webRoot;
  httpConfig.corsOrigin = corsOrigin;
  httpConfig.specializationsRegistered = specializationRegistry->registeredTopics();
  httpConfig.seenSpecializationsProvider = [specializationRegistry]() { return specializationRegistry->seenTopics(); };
  for (const aegis::config::TopicSpec& spec : config.topics) {
    aegis::api::ApiTopicInfo info;
    info.id = spec.id;
    info.topic = spec.typeName;
    info.type = aegis::umaa::shortTypeName(spec.typeName);
    info.staleAfterS = spec.staleAfterS;
    info.lateJoin = spec.lateJoin;
    info.configured = true;
    info.supported = aegis::umaa::isSupportedTopicType(spec.typeName);
    httpConfig.topics.push_back(info);
  }

  aegis::http::HttpServer server(httpConfig, [store] { return store->snapshot(); }, store->channelStore());

  // Bind before serving so a port conflict is a startup failure with a clear
  // message, not a silently dead server behind a daemon that looks healthy.
  if (server.bindToPort() < 0) {
    std::cerr << "aegisd: failed to bind " << config.api.bind << ":" << config.api.port << std::endl;
    dispatcher.stop();
    if (discovery != nullptr) {
      discovery->stop();
    }
    for (auto it = runtimes.rbegin(); it != runtimes.rend(); ++it) {
      (*it)->stop();
    }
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
  specializationRegistry->stopAll();
  if (discovery != nullptr) {
    discovery->stop();
  }
  for (auto it = runtimes.rbegin(); it != runtimes.rend(); ++it) {
    (*it)->stop();
  }
  return 0;
}
