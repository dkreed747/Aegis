#ifndef AEGIS_HTTP_HEALTHCHECK_HPP_
#define AEGIS_HTTP_HEALTHCHECK_HPP_

#include <cstdint>
#include <string>

namespace aegis::http {

//! \brief Issues a loopback GET to /healthz and reports whether it answered.
//!
//! Lives here rather than in the daemon so cpp-httplib stays confined to
//! aegis-http. The container HEALTHCHECK runs `aegisd --healthcheck`, which
//! means the runtime image needs no curl.
bool checkHealth(const std::string& host, int32_t port, int32_t timeoutSeconds);

}  // namespace aegis::http

#endif  // AEGIS_HTTP_HEALTHCHECK_HPP_
