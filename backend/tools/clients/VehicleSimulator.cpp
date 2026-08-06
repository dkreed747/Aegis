#include "clients/VehicleSimulator.hpp"

#include <chrono>
#include <cmath>

static const aegis::core::flt64_t kTwoPi = 6.283185307179586;
static const aegis::core::flt64_t kCirclePeriodSeconds = 180.0;
static const aegis::core::flt64_t kCircleRadiusDegrees = 0.0015;
static const aegis::core::flt64_t kMetersPerDegree = 111320.0;
static const aegis::core::flt64_t kNominalDepthMeters = 7.57;
static const aegis::core::flt64_t kNominalAltitudeMeters = 10.41;
static const aegis::core::flt64_t kPitchAmplitudeRadians = 0.097;
static const aegis::core::flt64_t kRollAmplitudeRadians = 0.02;
static const aegis::core::flt64_t kStwFactor = 0.95;

static const aegis::core::flt64_t kAngularRate = kTwoPi / kCirclePeriodSeconds;
static const aegis::core::flt64_t kGroundSpeedMps = kCircleRadiusDegrees * kAngularRate * kMetersPerDegree;

static ::UMAA::Common::Measurement::DateTime nowTimestamp() {
  const std::chrono::system_clock::duration now = std::chrono::system_clock::now().time_since_epoch();
  const int64_t totalNanos = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(totalNanos / 1000000000LL);
  stamp.nanoseconds(static_cast<int32_t>(totalNanos % 1000000000LL));
  return stamp;
}

static aegis::core::flt64_t normalizeAngle(aegis::core::flt64_t radians) {
  aegis::core::flt64_t value = std::fmod(radians, kTwoPi);
  if (value < 0.0) {
    value += kTwoPi;
  }
  return value;
}

namespace aegis::tools {

VehicleSimulator::VehicleSimulator(const std::array<uint8_t, 16>& sourceId, core::flt64_t originLatitudeDeg,
                                   core::flt64_t originLongitudeDeg)
    : sourceId_(sourceId),
      sasServiceId_(sourceId),
      originLatitudeDeg_(originLatitudeDeg),
      originLongitudeDeg_(originLongitudeDeg) {
  // A related-but-distinct service GUID, so the payload merge key and the
  // vehicle key are visibly different things.
  sasServiceId_[15] = static_cast<uint8_t>(sasServiceId_[15] ^ 0x5AU);
}

core::flt64_t VehicleSimulator::currentPhase() const { return (kTwoPi * elapsedSeconds_) / kCirclePeriodSeconds; }

::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType VehicleSimulator::step(core::flt64_t deltaSeconds) {
  elapsedSeconds_ += deltaSeconds;
  const core::flt64_t phase = currentPhase();

  ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType report;

  ::UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(originLatitudeDeg_ + (kCircleRadiusDegrees * std::sin(phase)));
  position.geodeticLongitude(originLongitudeDeg_ + (kCircleRadiusDegrees * std::cos(phase)));
  report.position(position);

  // Compass course of the actual motion (lat ~ sin, lon ~ cos gives course
  // -phase), so the map arrowhead, the 3D model and the derived body-frame
  // channels all agree with the track.
  const core::flt64_t heading = normalizeAngle(-phase);

  ::UMAA::Common::Orientation::Orientation3DNEDType attitude;
  ::UMAA::Common::Orientation::RollXNEDType roll;
  roll.roll(kRollAmplitudeRadians * std::sin(phase * 3.0));
  ::UMAA::Common::Orientation::PitchYNEDType pitch;
  pitch.pitch(-kPitchAmplitudeRadians + (kPitchAmplitudeRadians * 0.3 * std::sin(phase * 2.0)));
  ::UMAA::Common::Orientation::YawZNEDType yaw;
  yaw.yaw(heading);
  attitude.roll(roll);
  attitude.pitch(pitch);
  attitude.yaw(yaw);
  report.attitude(attitude);

  report.course(heading);
  report.depth(kNominalDepthMeters + std::sin(phase * 1.5));
  report.altitudeASF(kNominalAltitudeMeters - std::sin(phase * 1.5));

  report.timeStamp(nowTimestamp());

  ::UMAA::Common::IdentifierType source;
  source.id(sourceId_);
  report.source(source);

  return report;
}

::UMAA::SA::SpeedStatus::SpeedReportType VehicleSimulator::speedReport() const {
  ::UMAA::SA::SpeedStatus::SpeedReportType report;
  report.speedOverGround(kGroundSpeedMps);
  report.speedThroughWater(kGroundSpeedMps * kStwFactor);
  // mode and speedThroughAir stay absent on purpose: the console must render
  // optional gaps, and the sim should exercise them.
  report.timeStamp(nowTimestamp());
  ::UMAA::Common::IdentifierType source;
  source.id(sourceId_);
  report.source(source);
  return report;
}

::UMAA::SA::VelocityStatus::VelocityReportType VehicleSimulator::velocityReport() const {
  const core::flt64_t phase = currentPhase();

  ::UMAA::SA::VelocityStatus::VelocityReportType report;

  // Exact derivatives of the pose model, so surge ~= SOG and sway ~= 0 on the
  // console is a visual proof of the NED->body rotation.
  ::UMAA::Common::Measurement::Velocity3DPlatformNEDType velocity;
  velocity.northSpeed(kGroundSpeedMps * std::cos(phase));
  velocity.eastSpeed(-kGroundSpeedMps * std::sin(phase));
  velocity.downSpeed(1.5 * kAngularRate * std::cos(phase * 1.5));
  report.velocity(velocity);

  ::UMAA::Common::Measurement::OrientationVel3D attitudeRate;
  attitudeRate.rollRate(kRollAmplitudeRadians * 3.0 * kAngularRate * std::cos(phase * 3.0));
  attitudeRate.pitchRate(kPitchAmplitudeRadians * 0.3 * 2.0 * kAngularRate * std::cos(phase * 2.0));
  attitudeRate.yawRate(-kAngularRate);
  report.attitudeRate(attitudeRate);

  report.timeStamp(nowTimestamp());
  ::UMAA::Common::IdentifierType source;
  source.id(sourceId_);
  report.source(source);
  return report;
}

::UMAA::SEM::SASStatus::SASStatusReportType VehicleSimulator::sasStatusReport() const {
  ::UMAA::SEM::SASStatus::SASStatusReportType report;
  report.currentState(::UMAA::Common::MaritimeEnumeration::ActivationStateEnumModule::ActivationStateEnumType::ACTIVE);
  report.timeStamp(nowTimestamp());
  ::UMAA::Common::IdentifierType source;
  source.id(sasServiceId_);
  source.parentID(sourceId_);
  report.source(source);
  return report;
}

::UMAA::SEM::SASConfig::SASConfigReportType VehicleSimulator::sasConfigReport() const {
  ::UMAA::SEM::SASConfig::SASConfigReportType report;
  report.autoOffMode(::UMAA::Common::MaritimeEnumeration::AutoOffModeEnumModule::AutoOffModeEnumType::DEACTIVATE);
  report.name("uri://aegis-sim/sas/hf-900khz");
  report.timeStamp(nowTimestamp());
  ::UMAA::Common::IdentifierType source;
  source.id(sasServiceId_);
  source.parentID(sourceId_);
  report.source(source);
  return report;
}

}  // namespace aegis::tools
