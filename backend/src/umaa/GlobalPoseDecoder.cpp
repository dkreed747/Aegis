#include "aegis/umaa/GlobalPoseDecoder.hpp"

#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

void GlobalPoseDecoder::operator()(const ::UMAA::SA::GlobalPoseStatus::GlobalPoseReportType& sample,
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

  sink->applyPose(vehicleFromSaSource(sample.source()), pose);
}

}  // namespace aegis::umaa
