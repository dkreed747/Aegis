#ifndef AEGIS_TEST_HTTP_HTTPSERVERFIXTURE_HPP_
#define AEGIS_TEST_HTTP_HTTPSERVERFIXTURE_HPP_

#include <arpa/inet.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <httplib.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "aegis/http/HttpServer.hpp"
#include "aegis/state/MonitorSnapshot.hpp"
#include "aegis/test/SnapshotBuilder.hpp"

//! \brief The snapshot source, as a mock so tests can assert call counts --
//! the header documents that the provider is called per request, not cached.
class MockSnapshotProvider {
 public:
  MOCK_METHOD(std::shared_ptr<const aegis::state::MonitorSnapshot>, provide, (), (const));
};

//! \brief The live view of specialization topics seen on the bus.
class MockSpecializationsSeen {
 public:
  MOCK_METHOD(std::vector<std::string>, seen, (), (const));
};

//! \brief Binds an HttpServer on an ephemeral port and serves it on a thread.
//!
//! Port 0 is what makes this safe under `ctest -j`: every instance gets its own
//! free port, so no RESOURCE_LOCK and no fixed-port collisions. bind_to_any_port
//! calls listen(2), so the kernel backlog accepts connections the moment bind
//! returns -- no readiness poll is needed before the first request.
class HttpServerHarness {
 public:
  HttpServerHarness(aegis::http::HttpServerConfig config, std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot,
                    std::shared_ptr<aegis::state::ChannelStore> channelStore = nullptr)
      : snapshot_(std::move(snapshot)) {
    config.bindAddress = "127.0.0.1";
    config.port = 0;
    server_ = std::make_unique<aegis::http::HttpServer>(
        std::move(config), [this]() { return snapshot_; }, std::move(channelStore));
    start();
  }

  HttpServerHarness(aegis::http::HttpServerConfig config, aegis::http::HttpServer::SnapshotProvider provider,
                    std::shared_ptr<aegis::state::ChannelStore> channelStore = nullptr) {
    config.bindAddress = "127.0.0.1";
    config.port = 0;
    server_ =
        std::make_unique<aegis::http::HttpServer>(std::move(config), std::move(provider), std::move(channelStore));
    start();
  }

  ~HttpServerHarness() { shutdown(); }

  HttpServerHarness(const HttpServerHarness&) = delete;
  HttpServerHarness& operator=(const HttpServerHarness&) = delete;

  int32_t port() const { return port_; }

  //! \brief A client with a bounded read timeout, so a hung stream fails the
  //! test at an assertion rather than at the ctest timeout.
  std::unique_ptr<httplib::Client> client(int32_t readTimeoutSeconds = 2) const {
    std::unique_ptr<httplib::Client> cli = std::make_unique<httplib::Client>("127.0.0.1", port_);
    cli->set_read_timeout(readTimeoutSeconds, 0);
    cli->set_connection_timeout(2, 0);
    return cli;
  }

  void shutdown() {
    if (server_ == nullptr) {
      return;
    }
    server_->stop();
    if (serveThread_.joinable()) {
      serveThread_.join();
    }
    server_.reset();
  }

 private:
  void start() {
    port_ = server_->bindToPort();
    ASSERT_GT(port_, 0) << "bind_to_any_port failed";
    serveThread_ = std::thread([this]() { server_->serve(); });
  }

  std::shared_ptr<const aegis::state::MonitorSnapshot> snapshot_;
  std::unique_ptr<aegis::http::HttpServer> server_;
  std::thread serveThread_;
  int32_t port_ = -1;
};

//! \brief A raw HTTP/1.1 GET returning the response verbatim, headers included.
//!
//! Needed for the precompressed-asset path: the vendored httplib is built
//! without CPPHTTPLIB_ZLIB_SUPPORT, so its client rejects a `Content-Encoding:
//! gzip` response it cannot inflate. A browser reading a .gz sibling does no
//! such thing, and a socket models that faithfully.
inline std::string rawGet(int32_t port, const std::string& path, const std::string& extraHeaders) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    return std::string();
  }
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = inet_addr("127.0.0.1");

  timeval timeout{};
  timeout.tv_sec = 2;
  ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    ::close(fd);
    return std::string();
  }

  const std::string request =
      "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n" + extraHeaders + "\r\n";
  if (::send(fd, request.data(), request.size(), 0) < 0) {
    ::close(fd);
    return std::string();
  }

  std::string response;
  char buffer[4096];
  ssize_t got = ::recv(fd, buffer, sizeof(buffer), 0);
  while (got > 0) {
    response.append(buffer, static_cast<size_t>(got));
    got = ::recv(fd, buffer, sizeof(buffer), 0);
  }
  ::close(fd);
  return response;
}

//! \brief A default config: no web root, no CORS, fast heartbeat for tests.
inline aegis::http::HttpServerConfig testConfig() {
  aegis::http::HttpServerConfig config;
  config.tickHz = 20;
  config.heartbeatMs = 10000;
  config.maxSessions = 4;
  return config;
}

inline std::shared_ptr<const aegis::state::MonitorSnapshot> sharedSnapshot(bool withOptionals = true) {
  return std::make_shared<const aegis::state::MonitorSnapshot>(aegis::test::makeSnapshot(withOptionals));
}

#endif  // AEGIS_TEST_HTTP_HTTPSERVERFIXTURE_HPP_
