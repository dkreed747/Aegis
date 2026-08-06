#include "aegis/umaa/SpeedDecoder.hpp"

#include "aegis/umaa/UmaaIdentity.hpp"

namespace aegis::umaa {

void SpeedDecoder::operator()(const ::UMAA::SA::SpeedStatus::SpeedReportType& sample, const core::SampleMeta& meta,
                              state::IStateSink* sink) const {
  if ((sink == nullptr) || !meta.validData) {
    return;
  }

  state::SpeedSample speed;
  speed.receptionMonotonicNs = meta.receptionMonotonicNs;
  speed.sourceEpochNs = toEpochNanos(sample.timeStamp());

  if (sample.speedOverGround().has_value()) {
    speed.sogMps = sample.speedOverGround().value();
  }
  if (sample.speedThroughWater().has_value()) {
    speed.stwMps = sample.speedThroughWater().value();
  }
  // speedThroughAir is deliberately ignored: this is a UUV console.

  sink->applySpeed(vehicleFromSaSource(sample.source()), speed);
}

}  // namespace aegis::umaa
