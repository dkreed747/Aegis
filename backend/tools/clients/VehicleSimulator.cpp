#include "clients/VehicleSimulator.hpp"

#include <chrono>
#include <cmath>

static const aegis::core::flt64_t kTwoPi = 6.283185307179586;
static const aegis::core::flt64_t kCirclePeriodSeconds = 180.0;
static const aegis::core::flt64_t kCircleRadiusDegrees = 0.0015;
static const aegis::core::flt64_t kNominalDepthMeters = 7.57;
static const aegis::core::flt64_t kNominalAltitudeMeters = 10.41;
static const aegis::core::flt64_t kPitchAmplitudeRadians = 0.097;
static const aegis::core::flt64_t kRollAmplitudeRadians = 0.02;

namespace aegis::tools {

VehicleSimulator::VehicleSimulator(const std::array<uint8_t, 16>& sourceId,
                                   core::flt64_t originLatitudeDeg,
                                   core::flt64_t originLongitudeDeg)
    : sourceId_(sourceId),
      originLatitudeDeg_(originLatitudeDeg),
      originLongitudeDeg_(originLongitudeDeg) {}

::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType VehicleSimulator::step(
    core::flt64_t deltaSeconds) {
  elapsedSeconds_ += deltaSeconds;
  const core::flt64_t phase = (kTwoPi * elapsedSeconds_) / kCirclePeriodSeconds;

  ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType report;

  ::UMAA::Common::Measurement::GeoPosition2D position;
  position.geodeticLatitude(originLatitudeDeg_ +
                            (kCircleRadiusDegrees * std::sin(phase)));
  position.geodeticLongitude(originLongitudeDeg_ +
                             (kCircleRadiusDegrees * std::cos(phase)));
  report.position(position);

  // Heading is the tangent to the circle, so the map arrowhead and the 3D
  // model turn coherently with the track rather than drifting sideways.
  const core::flt64_t heading = std::fmod(phase + (kTwoPi / 4.0), kTwoPi);

  ::UMAA::Common::Orientation::Orientation3DNEDType attitude;
  ::UMAA::Common::Orientation::RollXNEDType roll;
  roll.roll(kRollAmplitudeRadians * std::sin(phase * 3.0));
  ::UMAA::Common::Orientation::PitchYNEDType pitch;
  pitch.pitch(-kPitchAmplitudeRadians +
              (kPitchAmplitudeRadians * 0.3 * std::sin(phase * 2.0)));
  ::UMAA::Common::Orientation::YawZNEDType yaw;
  yaw.yaw(heading);
  attitude.roll(roll);
  attitude.pitch(pitch);
  attitude.yaw(yaw);
  report.attitude(attitude);

  report.course(heading);
  report.depth(kNominalDepthMeters + std::sin(phase * 1.5));
  report.altitudeASF(kNominalAltitudeMeters - std::sin(phase * 1.5));

  const std::chrono::system_clock::duration now =
      std::chrono::system_clock::now().time_since_epoch();
  const int64_t totalNanos =
      std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
  ::UMAA::Common::Measurement::DateTime stamp;
  stamp.seconds(totalNanos / 1000000000LL);
  stamp.nanoseconds(static_cast<int32_t>(totalNanos % 1000000000LL));
  report.timeStamp(stamp);

  ::UMAA::Common::IdentifierType source;
  source.id(sourceId_);
  report.source(source);

  return report;
}

}  // namespace aegis::tools
