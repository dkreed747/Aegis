#include "aegis/http/HealthCheck.hpp"

#include <gtest/gtest.h>

#include "http/HttpServerFixture.hpp"

//! This is what the container HEALTHCHECK runs. If it lies, an orchestrator
//! either kills a healthy daemon or keeps routing traffic at a dead one.
TEST(HealthCheckTest, ReportsHealthyAgainstARunningServer) {
  // GIVEN: a served HTTP server
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: the loopback probe runs against its port
  const bool healthy = aegis::http::checkHealth("127.0.0.1", harness.port(), 3);

  // THEN: it reports healthy
  EXPECT_TRUE(healthy);
}

TEST(HealthCheckTest, ReportsUnhealthyAfterTheServerStops) {
  // GIVEN: a server that has been stopped
  HttpServerHarness harness(testConfig(), sharedSnapshot());
  const int32_t port = harness.port();
  harness.shutdown();

  // WHEN: the loopback probe runs against the now-closed port
  const bool healthy = aegis::http::checkHealth("127.0.0.1", port, 1);

  // THEN: it reports unhealthy rather than hanging or throwing
  EXPECT_FALSE(healthy);
}
