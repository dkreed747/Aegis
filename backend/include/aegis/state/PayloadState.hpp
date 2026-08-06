#ifndef AEGIS_STATE_PAYLOADSTATE_HPP_
#define AEGIS_STATE_PAYLOADSTATE_HPP_

#include <cstdint>
#include <optional>
#include <string>

namespace aegis::state {

//! \brief One payload service on a vehicle, merged from its status and config
//! report streams (for SAS: SASStatusReportType + SASConfigReportType, keyed
//! by the shared service source GUID).
struct PayloadState {
  //! The service source GUID, canonical dashed lowercase.
  std::string id;
  std::optional<std::string> nameUri;
  //! From the status stream; "OFFLINE" until one arrives.
  std::string state = "OFFLINE";
  std::optional<std::string> autoOffMode;
  uint64_t lastStatusMonotonicNs = 0U;
};

}  // namespace aegis::state

#endif  // AEGIS_STATE_PAYLOADSTATE_HPP_
