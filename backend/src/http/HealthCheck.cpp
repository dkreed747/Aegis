#include "aegis/http/HealthCheck.hpp"

#include <httplib.h>

namespace aegis::http {

bool checkHealth(const std::string& host, int32_t port,
                 int32_t timeoutSeconds) {
  httplib::Client client(host, static_cast<int>(port));
  client.set_connection_timeout(timeoutSeconds, 0);
  client.set_read_timeout(timeoutSeconds, 0);
  const httplib::Result result = client.Get("/healthz");
  return static_cast<bool>(result) && (result->status == 200);
}

}  // namespace aegis::http
