#ifndef AEGIS_STATE_SASSTATUSSAMPLE_HPP_
#define AEGIS_STATE_SASSTATUSSAMPLE_HPP_

#include <cstdint>
#include <string>

namespace aegis::state {

//! \brief SASStatusReportType in Aegis terms: just an activation state word.
struct SasStatusSample {
  uint64_t receptionMonotonicNs = 0U;
  int64_t sourceEpochNs = 0;

  //! ACTIVE | ERROR | OFF | READY | STANDBY | UNKNOWN
  std::string state;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_SASSTATUSSAMPLE_HPP_
