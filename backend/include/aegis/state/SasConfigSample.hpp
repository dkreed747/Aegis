#ifndef AEGIS_STATE_SASCONFIGSAMPLE_HPP_
#define AEGIS_STATE_SASCONFIGSAMPLE_HPP_

#include <cstdint>
#include <string>

namespace aegis::state {

//! \brief SASConfigReportType in Aegis terms. The UMAA type has no frequency
//! or mode fields -- configuration is a named profile URI, so the payload
//! card shows that string.
struct SasConfigSample {
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;

  std::string nameUri;
  //! DEACTIVATE | SHUTDOWN | UNKNOWN
  std::string autoOffMode;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_SASCONFIGSAMPLE_HPP_
