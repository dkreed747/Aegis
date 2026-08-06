#include "aegis/umaa/GlobalPoseDecoder.hpp"

#include "aegis/core/Guid.hpp"

static const int64_t kNanosPerSecond = 1000000000LL;
static const aegis::core::flt64_t kRadiansToDegrees = 57.29577951308232;

static aegis::core::Guid toGuid(const std::array<uint8_t, 16>& bytes) {
  aegis::core::Guid::Bytes copy{};
  for (std::size_t i = 0U; i < copy.size(); ++i) {
    copy[i] = bytes[i];
  }
  return aegis::core::Guid(copy);
}

namespace aegis::umaa {

int64_t toEpochNanos(const ::UMAA::Common::Measurement::DateTime& timestamp) {
  return (static_cast<int64_t>(timestamp.seconds()) * kNanosPerSecond) +
         static_cast<int64_t>(timestamp.nanoseconds());
}

void GlobalPoseDecoder::operator()(
    const ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType& sample,
    const core::SampleMeta& meta, state::IStateSink* sink) const {
  if ((sink == nullptr) || !meta.validData) {
    return;
  }

  state::PoseSample pose;
  pose.receptionMonotonicNs = meta.receptionMonotonicNs;
  pose.sourceEpochNs = toEpochNanos(sample.timeStamp());

  pose.latitudeDeg = sample.position().geodeticLatitude();
  pose.longitudeDeg = sample.position().geodeticLongitude();

  // Orientation3DNEDType wraps each axis in its own struct, so the value needs
  // a second accessor. Units are Radian per Measurements.idl (RollAngle,
  // PitchAngle, YawAngle, CourseTrueNorth all declare minInclusive
  // -6.28318530718); the console shows degrees.
  pose.rollDeg = sample.attitude().roll().roll() * kRadiansToDegrees;
  pose.pitchDeg = sample.attitude().pitch().pitch() * kRadiansToDegrees;
  pose.yawDeg = sample.attitude().yaw().yaw() * kRadiansToDegrees;
  pose.courseDeg = sample.course() * kRadiansToDegrees;

  if (sample.depth().has_value()) {
    pose.depthMeters = sample.depth().value();
  }
  // altitudeASF is "above sea floor", which is the design's "Alt above floor".
  // altitudeAGL is a different quantity and would be wrong here.
  if (sample.altitudeASF().has_value()) {
    pose.altitudeAboveFloorMeters = sample.altitudeASF().value();
  }

  const state::VehicleId vehicle(toGuid(sample.source().id()),
                                 toGuid(sample.source().parentID()));
  sink->applyPose(vehicle, pose);
}

}  // namespace aegis::umaa
