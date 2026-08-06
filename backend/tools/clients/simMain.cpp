#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <dds/dds.hpp>
#include <iostream>
#include <string>
#include <thread>

#include "aegis/dds/QosCatalog.hpp"
#include "clients/VehicleSimulator.hpp"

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

int main(int argc, char** argv) {
  const int32_t domainId = static_cast<int32_t>(
      std::atoi(argValue(argc, argv, "--domain", "0").c_str()));
  const int32_t rateHz = static_cast<int32_t>(
      std::atoi(argValue(argc, argv, "--rate-hz", "24").c_str()));

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  const std::array<uint8_t, 16> sourceId = {0x7f, 0x3a, 0x1c, 0x02, 0x9b, 0x4e,
                                            0x4d, 0x21, 0xa0, 0xf5, 0x11, 0x22,
                                            0x33, 0x44, 0x55, 0xaa};

  dds::domain::DomainParticipant participant(domainId);
  dds::pub::Publisher publisher(participant);
  dds::topic::Topic<PoseType> topic(
      participant, UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic);
  dds::pub::DataWriter<PoseType> writer(publisher, topic,
                                        aegis::dds::compatibleWriterQos());

  aegis::tools::VehicleSimulator simulator(sourceId, 42.218514, -80.065171);

  const int32_t safeRate = (rateHz > 0) ? rateHz : 24;
  const std::chrono::milliseconds period(1000 / safeRate);
  const aegis::core::flt64_t deltaSeconds =
      1.0 / static_cast<aegis::core::flt64_t>(safeRate);

  std::cout << "aegis-vehicle-sim: publishing "
            << UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic
            << " on domain " << domainId << " at " << safeRate << " Hz"
            << std::endl;
  std::cout << "  source: 7f3a1c02-9b4e-4d21-a0f5-1122334455aa" << std::endl;

  while (g_running.load()) {
    writer.write(simulator.step(deltaSeconds));
    std::this_thread::sleep_for(period);
  }

  std::cout << "aegis-vehicle-sim: stopping" << std::endl;
  return 0;
}
