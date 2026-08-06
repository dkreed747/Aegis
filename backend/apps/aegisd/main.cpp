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

static std::string argValue(int argc, char** argv, const std::string& flag,
                            const std::string& fallback) {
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

int main(int argc, char** argv) {
  if (hasFlag(argc, argv, "--version")) {
    std::cout << "aegisd 0.1.0" << std::endl;
    return 0;
  }
  const std::string bind = argValue(argc, argv, "--bind", "127.0.0.1");
  const int32_t port = static_cast<int32_t>(
      std::atoi(argValue(argc, argv, "--port", "8420").c_str()));

  if (hasFlag(argc, argv, "--healthcheck")) {
    // The container HEALTHCHECK runs the binary itself, so the runtime image
    // needs no curl. Probe loopback rather than the bind address: the server
    // may be bound to 0.0.0.0, which is not a connectable destination.
    const bool healthy = aegis::http::checkHealth("127.0.0.1", port, 3);
    std::cout << (healthy ? "ok" : "unhealthy") << std::endl;
    return healthy ? 0 : 1;
  }
  const int32_t domainId = static_cast<int32_t>(
      std::atoi(argValue(argc, argv, "--domain", "0").c_str()));
  const std::string webRoot = argValue(argc, argv, "--www", "");

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  std::shared_ptr<aegis::core::SteadyMonotonicClock> clock =
      std::make_shared<aegis::core::SteadyMonotonicClock>();
  std::shared_ptr<aegis::state::StateStore> store =
      std::make_shared<aegis::state::StateStore>(clock);

  std::shared_ptr<aegis::health::TopicHealthRecorder> poseHealth =
      std::make_shared<aegis::health::TopicHealthRecorder>(
          "GlobalPose", UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic,
          "GlobalPoseReportType", 0.5, 10.0);

  store->setHealthProvider(
      [poseHealth, clock]() -> std::vector<aegis::health::TopicHealthRecord> {
        std::vector<aegis::health::TopicHealthRecord> records;
        records.push_back(poseHealth->snapshot(clock->nowNanos(), 0));
        return records;
      });

  aegis::core::SampleDispatcher dispatcher(clock,
                                           std::chrono::milliseconds(50));
  dispatcher.setTickHandler([store](uint64_t nowNs) { store->flush(nowNs); });

  aegis::dds::DdsParticipant participant(domainId);
  const aegis::umaa::GlobalPoseDecoder decoder;

  aegis::dds::ListeningReader<PoseType> poseReader(
      participant.participant(), participant.subscriber(),
      UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic, "GlobalPose",
      aegis::dds::monitorReaderQos(), poseHealth, clock, &dispatcher,
      [store, decoder](const PoseType& sample,
                       const aegis::core::SampleMeta& meta) {
        decoder(sample, meta, store.get());
      });

  poseReader.start();
  dispatcher.start();

  aegis::http::HttpServerConfig httpConfig;
  httpConfig.bindAddress = bind;
  httpConfig.port = port;
  httpConfig.webRoot = webRoot;

  aegis::http::HttpServer server(httpConfig,
                                 [store] { return store->snapshot(); });

  // Bind before serving so a port conflict is a startup failure with a clear
  // message, not a silently dead server behind a daemon that looks healthy.
  if (server.bindToPort() < 0) {
    std::cerr << "aegisd: failed to bind " << bind << ":" << port << std::endl;
    dispatcher.stop();
    poseReader.stop();
    return 1;
  }

  std::thread httpThread([&server] { server.serve(); });

  std::cout << "aegisd listening on http://" << bind << ":" << port
            << "  (DDS domain " << domainId << ")" << std::endl;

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
