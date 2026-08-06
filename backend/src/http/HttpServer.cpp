#include "aegis/http/HttpServer.hpp"

#include <httplib.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <utility>

#include "aegis/api/SnapshotSerializer.hpp"
#include "aegis/core/Guid.hpp"

static const char* kJsonContentType = "application/json";
static const char* kEventStreamContentType = "text/event-stream";

static std::string sseFrame(const char* event, uint64_t id,
                            const std::string& data) {
  std::string frame;
  frame.reserve(data.size() + 64U);
  frame.append("event: ");
  frame.append(event);
  frame.append("\nid: ");
  frame.append(std::to_string(id));
  frame.append("\ndata: ");
  frame.append(data);
  frame.append("\n\n");
  return frame;
}

static std::string errorBody(const std::string& code,
                             const std::string& message) {
  std::string out;
  out.append("{\"v\":1,\"error\":{\"code\":\"");
  out.append(code);
  out.append("\",\"message\":\"");
  out.append(message);
  out.append("\"}}");
  return out;
}

namespace aegis::http {

class HttpServer::Impl {
 public:
  struct StreamCursor {
    bool helloSent = false;
    uint64_t lastSentSeq = 0U;
    uint64_t lastHealthSeq = 0U;
    std::chrono::steady_clock::time_point lastHeartbeat{};
  };

  Impl(HttpServerConfig config, SnapshotProvider snapshotProvider)
      : config_(std::move(config)),
        snapshotProvider_(std::move(snapshotProvider)) {
    // Ownership transfer into httplib's vendored raw-pointer API.
    const int32_t poolSize = config_.maxSessions + 8;
    server_.new_task_queue = [poolSize] {
      return new httplib::ThreadPool(static_cast<size_t>(poolSize));  // NOLINT
    };
    // A wedged client must release its worker rather than pin it until TCP
    // gives up, which can take minutes.
    server_.set_write_timeout(5, 0);
    registerRoutes();
  }

  bool listen() {
    return server_.listen(config_.bindAddress.c_str(),
                          static_cast<int>(config_.port));
  }

  int32_t bindToPort() {
    if (config_.port == 0) {
      // Port 0 means "any free port", which tests use so they never collide.
      return static_cast<int32_t>(
          server_.bind_to_any_port(config_.bindAddress.c_str()));
    }
    const bool bound = server_.bind_to_port(config_.bindAddress.c_str(),
                                            static_cast<int>(config_.port));
    return bound ? config_.port : -1;
  }

  void serve() { server_.listen_after_bind(); }

  void stop() {
    running_.store(false);
    server_.stop();
  }

 private:
  void registerRoutes() {
    server_.Get("/api/v1/config",
                [this](const httplib::Request&, httplib::Response& response) {
                  response.set_content(
                      api::serializeConfig(config_.tickHz, config_.heartbeatMs,
                                           config_.maxSessions),
                      kJsonContentType);
                });

    server_.Get("/api/v1/vehicles", [this](const httplib::Request&,
                                           httplib::Response& response) {
      response.set_content(api::serializeVehicleList(*snapshotProvider_()),
                           kJsonContentType);
    });

    server_.Get(
        R"(/api/v1/vehicles/([^/]+)/snapshot)",
        [this](const httplib::Request& request, httplib::Response& response) {
          state::VehicleId vehicle;
          if (!resolveVehicle(request.matches[1].str(), &vehicle)) {
            response.status = 404;
            response.set_content(
                errorBody("vehicle_not_found", "no such vehicle"),
                kJsonContentType);
            return;
          }
          response.set_content(
              api::serializeSnapshot(*snapshotProvider_(), vehicle),
              kJsonContentType);
        });

    server_.Get(
        R"(/api/v1/vehicles/([^/]+)/stream)",
        [this](const httplib::Request& request, httplib::Response& response) {
          streamVehicle(request.matches[1].str(), response);
        });

    server_.Get("/api/v1/health", [this](const httplib::Request&,
                                         httplib::Response& response) {
      response.set_content(api::serializeHealth(*snapshotProvider_()),
                           kJsonContentType);
    });

    server_.Get("/healthz",
                [](const httplib::Request&, httplib::Response& response) {
                  response.set_content("{\"status\":\"ok\"}", kJsonContentType);
                });

    if (!config_.webRoot.empty()) {
      server_.set_mount_point("/", config_.webRoot);
    }
  }

  bool resolveVehicle(const std::string& text, state::VehicleId* out) const {
    core::Guid id;
    if (!core::Guid::tryParse(text, &id)) {
      return false;
    }
    *out = state::VehicleId(id);
    return true;
  }

  void streamVehicle(const std::string& vehicleText,
                     httplib::Response& response) {
    state::VehicleId vehicle;
    if (!resolveVehicle(vehicleText, &vehicle)) {
      response.status = 404;
      response.set_content(errorBody("vehicle_not_found", "no such vehicle"),
                           kJsonContentType);
      return;
    }

    // no-transform stops intermediaries re-chunking or re-compressing, and
    // X-Accel-Buffering defeats nginx's default response buffering, which is
    // the single most common way an SSE deployment silently breaks.
    response.set_header("Cache-Control", "no-store, no-transform");
    response.set_header("X-Accel-Buffering", "no");
    response.set_header("Connection", "keep-alive");

    const int32_t tickHz = (config_.tickHz > 0) ? config_.tickHz : 20;
    const std::chrono::milliseconds interval(1000 / tickHz);
    const int32_t heartbeatMs = config_.heartbeatMs;
    const std::string sessionId =
        "s_" + std::to_string(sessionCounter_.fetch_add(1U));

    // Per-connection cursor, owned by the content provider closure. It cannot
    // be thread_local: httplib's pool reuses worker threads across
    // connections, so a thread-local cursor would leak one client's position
    // into the next client to land on that thread.
    std::shared_ptr<StreamCursor> cursor = std::make_shared<StreamCursor>();

    response.set_chunked_content_provider(
        kEventStreamContentType,
        [this, vehicle, interval, heartbeatMs, sessionId, cursor](
            size_t offset, httplib::DataSink& sink) {
          static_cast<void>(offset);
          return pumpStream(vehicle, interval, heartbeatMs, sessionId,
                            cursor.get(), sink);
        });
  }

  bool pumpStream(const state::VehicleId& vehicle,
                  std::chrono::milliseconds interval, int32_t heartbeatMs,
                  const std::string& sessionId, StreamCursor* cursor,
                  httplib::DataSink& sink) {
    if (!running_.load()) {
      return false;
    }
    std::shared_ptr<const state::MonitorSnapshot> snapshot =
        snapshotProvider_();

    if (!sink.is_writable()) {
      return false;
    }

    // First call on this connection: retry hint plus the frame that declares
    // the positional array orders the client binds to. Gated on an explicit
    // flag, not on lastSentSeq == 0 -- sequence 0 is a legitimate value before
    // the store's first flush, and keying off it would re-send hello forever.
    if (!cursor->helloSent) {
      const std::string opening =
          "retry: 2000\n\n" +
          sseFrame(
              "hello", snapshot->sequence,
              api::serializeHello(*snapshot, sessionId,
                                  static_cast<int32_t>(1000 / interval.count()),
                                  heartbeatMs));
      if (!sink.write(opening.data(), opening.size())) {
        return false;
      }
      cursor->helloSent = true;
      cursor->lastSentSeq = snapshot->sequence;
      cursor->lastHealthSeq = snapshot->sequence;
      cursor->lastHeartbeat = std::chrono::steady_clock::now();
      return true;
    }

    if (snapshot->sequence == cursor->lastSentSeq) {
      // Nothing new. Sleep one tick regardless -- that is what guarantees the
      // loop turns over so a departed client is noticed and its worker
      // released. But emit the keep-alive comment on the HEARTBEAT interval,
      // not the tick interval: at 20 Hz the latter would be 200 comments per
      // heartbeat period, which is pure noise on an idle stream.
      std::this_thread::sleep_for(interval);
      const std::chrono::steady_clock::time_point now =
          std::chrono::steady_clock::now();
      const int64_t sinceBeatMs =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              now - cursor->lastHeartbeat)
              .count();
      if (sinceBeatMs < static_cast<int64_t>(heartbeatMs)) {
        return true;
      }
      cursor->lastHeartbeat = now;
      const std::string beat =
          ": hb " + std::to_string(snapshot->generatedEpochNs / 1000000) +
          "\n\n";
      return sink.write(beat.data(), beat.size());
    }

    std::string payload = sseFrame("tick", snapshot->sequence,
                                   api::serializeTick(*snapshot, vehicle));

    // Health is a 1 Hz concern, not a 24 Hz one; sending it on the tick path
    // would be 20x waste.
    const uint64_t healthEvery = static_cast<uint64_t>(
        (interval.count() > 0) ? (1000 / interval.count()) : 20);
    if ((snapshot->sequence - cursor->lastHealthSeq) >= healthEvery) {
      payload += sseFrame("health", snapshot->sequence,
                          api::serializeHealth(*snapshot));
      cursor->lastHealthSeq = snapshot->sequence;
    }

    cursor->lastSentSeq = snapshot->sequence;
    if (!sink.write(payload.data(), payload.size())) {
      return false;
    }
    std::this_thread::sleep_for(interval);
    return true;
  }

  HttpServerConfig config_;
  SnapshotProvider snapshotProvider_;
  httplib::Server server_;
  std::atomic<bool> running_{true};
  std::atomic<uint64_t> sessionCounter_{1U};
};

HttpServer::HttpServer(HttpServerConfig config,
                       SnapshotProvider snapshotProvider)
    : impl_(new Impl(std::move(config), std::move(snapshotProvider))) {}

HttpServer::~HttpServer() = default;

bool HttpServer::listen() { return impl_->listen(); }

int32_t HttpServer::bindToPort() { return impl_->bindToPort(); }

void HttpServer::serve() { impl_->serve(); }

void HttpServer::stop() { impl_->stop(); }

}  // namespace aegis::http
