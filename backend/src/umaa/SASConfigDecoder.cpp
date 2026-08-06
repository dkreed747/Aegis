#include "aegis/umaa/SASConfigDecoder.hpp"

#include <string>

#include "aegis/umaa/UmaaIdentity.hpp"

using AutoOffMode = UMAA::Common::MaritimeEnumeration::AutoOffModeEnumModule::AutoOffModeEnumType;

static std::string autoOffModeWord(AutoOffMode mode) {
  switch (mode) {
    case AutoOffMode::DEACTIVATE:
      return "DEACTIVATE";
    case AutoOffMode::SHUTDOWN:
      return "SHUTDOWN";
  }
  return "UNKNOWN";
}

namespace aegis::umaa {

void SASConfigDecoder::operator()(const ::UMAA::SEM::SASConfig::SASConfigReportType& sample,
                                  const core::SampleMeta& meta, state::IStateSink* sink) const {
  if ((sink == nullptr) || !meta.validData) {
    return;
  }

  state::SasConfigSample config;
  config.receptionMonotonicNs = meta.receptionMonotonicNs;
  config.sourceEpochNs = toEpochNanos(sample.timeStamp());
  config.nameUri = sample.name();
  config.autoOffMode = autoOffModeWord(sample.autoOffMode());

  sink->applySasConfig(vehicleFromServiceSource(sample.source()), toGuid(sample.source().id()), config);
}

}  // namespace aegis::umaa
