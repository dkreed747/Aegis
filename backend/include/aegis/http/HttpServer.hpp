#ifndef AEGIS_HTTP_HTTPSERVER_HPP_
#define AEGIS_HTTP_HTTPSERVER_HPP_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "aegis/api/SnapshotSerializer.hpp"
#include "aegis/state/ChannelStore.hpp"
#include "aegis/state/MonitorSnapshot.hpp"

namespace aegis::http {

struct HttpServerConfig {
  //! Loopback by default. Exposing the console is then a deliberate act -- the
  //! container CMD passes 0.0.0.0 explicitly, which is one readable line.
  std::string bindAddress = "127.0.0.1";
  int32_t port = 8420;
  int32_t tickHz = 20;
  int32_t heartbeatMs = 10000;
  int32_t maxSessions = 32;
  //! Directory holding the built SPA. Empty disables static serving.
  std::string webRoot;
  //! When non-empty, /api responses carry Access-Control-Allow-Origin for
  //! this origin (the Vite dev server). Empty -- the default -- sends no CORS
  //! headers at all.
  std::string corsOrigin;
  //! The configured topic table for /api/v1/config.
  std::vector<api::ApiTopicInfo> topics;
  //! Specialization topics the build can decode (static after startup).
  std::vector<std::string> specializationsRegistered;
  //! Live view of every specializationTopic seen on the bus; called on HTTP
  //! threads, so the provider must be internally synchronized.
  std::function<std::vector<std::string>()> seenSpecializationsProvider;
};

//! \brief REST + Server-Sent Events over vendored cpp-httplib.
//!
//! SSE rather than WebSocket because the data flow is one-directional: the
//! console is view-only, so client-to-server traffic is replay control at well
//! under 1 Hz. That buys free browser reconnection, free Last-Event-ID resync,
//! one origin for API and assets, and a stream any engineer can read with
//! `curl -N` on a boat.
//!
//! httplib is thread-per-connection, so each open stream owns one worker for
//! its lifetime. The pool is sized to maxSessions + 8 rather than left at the
//! default. Beyond a couple of hundred concurrent viewers this model is the
//! wrong one, and that is the documented trigger to move to WebSocket.
//!
//! cpp-httplib types are deliberately absent from this header; they live behind
//! the pimpl so no vendored type can reach a public Aegis header.
class HttpServer {
 public:
  using SnapshotProvider = std::function<std::shared_ptr<const state::MonitorSnapshot>()>;

  HttpServer(HttpServerConfig config, SnapshotProvider snapshotProvider,
             std::shared_ptr<state::ChannelStore> channelStore = nullptr);
  ~HttpServer();

  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;

  //! \brief Binds and serves until stop(). Returns false if the bind fails.
  bool listen();

  //! \brief Binds without serving, so a caller can learn the port first.
  //! Returns the bound port, or -1 on failure.
  int32_t bindToPort();
  void serve();

  void stop();

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace aegis::http

#endif  // AEGIS_HTTP_HTTPSERVER_HPP_
