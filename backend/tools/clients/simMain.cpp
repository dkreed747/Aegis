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
#include "clients/MissionScenario.hpp"
#include "clients/VehicleSimulator.hpp"

using PoseType = UMAA::SA::GlobalPoseStatus::GlobalPoseReportType;
using SpeedType = UMAA::SA::SpeedStatus::SpeedReportType;
using VelocityType = UMAA::SA::VelocityStatus::VelocityReportType;
using SasStatusType = UMAA::SEM::SASStatus::SASStatusReportType;
using SasConfigType = UMAA::SEM::SASConfig::SASConfigReportType;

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

int main(int argc, char** argv) {
  const int32_t domainId = static_cast<int32_t>(std::atoi(argValue(argc, argv, "--domain", "0").c_str()));
  const int32_t rateHz = static_cast<int32_t>(std::atoi(argValue(argc, argv, "--rate-hz", "24").c_str()));

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  const std::array<uint8_t, 16> sourceId = {0x7f, 0x3a, 0x1c, 0x02, 0x9b, 0x4e, 0x4d, 0x21,
                                            0xa0, 0xf5, 0x11, 0x22, 0x33, 0x44, 0x55, 0xaa};

  dds::domain::DomainParticipant participant(domainId);
  dds::pub::Publisher publisher(participant);

  dds::topic::Topic<PoseType> poseTopic(participant, UMAA::SA::GlobalPoseStatus::GlobalPoseReportTypeTopic);
  dds::pub::DataWriter<PoseType> poseWriter(publisher, poseTopic, aegis::dds::compatibleWriterQos());
  dds::topic::Topic<SpeedType> speedTopic(participant, UMAA::SA::SpeedStatus::SpeedReportTypeTopic);
  dds::pub::DataWriter<SpeedType> speedWriter(publisher, speedTopic, aegis::dds::compatibleWriterQos());
  dds::topic::Topic<VelocityType> velocityTopic(participant, UMAA::SA::VelocityStatus::VelocityReportTypeTopic);
  dds::pub::DataWriter<VelocityType> velocityWriter(publisher, velocityTopic, aegis::dds::compatibleWriterQos());
  dds::topic::Topic<SasStatusType> sasStatusTopic(participant, UMAA::SEM::SASStatus::SASStatusReportTypeTopic);
  dds::pub::DataWriter<SasStatusType> sasStatusWriter(publisher, sasStatusTopic, aegis::dds::compatibleWriterQos());
  dds::topic::Topic<SasConfigType> sasConfigTopic(participant, UMAA::SEM::SASConfig::SASConfigReportTypeTopic);
  dds::pub::DataWriter<SasConfigType> sasConfigWriter(publisher, sasConfigTopic, aegis::dds::compatibleWriterQos());

  aegis::tools::VehicleSimulator simulator(sourceId, 42.218514, -80.065171);
  aegis::tools::MissionScenario scenario(participant, publisher, sourceId, 42.218514, -80.065171);
  scenario.publishScenario();

  const int32_t safeRate = (rateHz > 0) ? rateHz : 24;
  const std::chrono::milliseconds period(1000 / safeRate);
  const aegis::core::flt64_t deltaSeconds = 1.0 / static_cast<aegis::core::flt64_t>(safeRate);

  std::cout << "aegis-vehicle-sim: publishing GlobalPose/Speed/Velocity at " << safeRate
            << " Hz + SASStatus/SASConfig at 1 Hz on domain " << domainId << std::endl;
  std::cout << "  source: 7f3a1c02-9b4e-4d21-a0f5-1122334455aa" << std::endl;

  int32_t ticksSinceSlow = safeRate;
  aegis::core::flt64_t elapsedSeconds = 0.0;
  while (g_running.load()) {
    poseWriter.write(simulator.step(deltaSeconds));
    speedWriter.write(simulator.speedReport());
    velocityWriter.write(simulator.velocityReport());
    elapsedSeconds += deltaSeconds;
    ++ticksSinceSlow;
    if (ticksSinceSlow >= safeRate) {
      sasStatusWriter.write(simulator.sasStatusReport());
      sasConfigWriter.write(simulator.sasConfigReport());
      scenario.publishExecutionTick(elapsedSeconds);
      ticksSinceSlow = 0;
    }
    std::this_thread::sleep_for(period);
  }

  std::cout << "aegis-vehicle-sim: stopping" << std::endl;
  return 0;
}
