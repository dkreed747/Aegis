#include "aegis/umaa/VelocityDecoder.hpp"

#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

void VelocityDecoder::operator()(const ::UMAA::SA::VelocityStatus::VelocityReportType& sample,
                                 const core::SampleMeta& meta, state::IStateSink* sink) const {
  if ((sink == nullptr) || !meta.validData) {
    return;
  }

  state::VelocitySample velocity;
  velocity.receptionMonotonicNs = meta.receptionMonotonicNs;
  velocity.sourceEpochNs = toEpochNanos(sample.timeStamp());

  velocity.northMps = sample.velocity().northSpeed();
  velocity.eastMps = sample.velocity().eastSpeed();
  velocity.downMps = sample.velocity().downSpeed();

  velocity.rollRateDps = sample.attitudeRate().rollRate() * kRadiansToDegrees;
  velocity.pitchRateDps = sample.attitudeRate().pitchRate() * kRadiansToDegrees;
  velocity.yawRateDps = sample.attitudeRate().yawRate() * kRadiansToDegrees;

  sink->applyVelocity(vehicleFromSaSource(sample.source()), velocity);
}

}  // namespace aegis::umaa
