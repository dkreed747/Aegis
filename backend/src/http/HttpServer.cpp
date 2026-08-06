#include "aegis/http/HttpServer.hpp"

#include <httplib.h>

#include <atomic>
#include <chrono>
#include <fstream>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

#include "aegis/api/ChannelHistorySerializer.hpp"
#include "aegis/api/SnapshotSerializer.hpp"
#include "aegis/api/StateDocSerializer.hpp"
#include "aegis/core/Guid.hpp"
#include "aegis/core/WallClock.hpp"

static const char* kJsonContentType = "application/json";
static const char* kEventStreamContentType = "text/event-stream";
static const uint32_t kHistoryDefaultPoints = 600U;
static const uint32_t kHistoryMaxPoints = 2000U;
static const int64_t kHistoryDefaultWindowMs = 60000LL;

static std::vector<std::string> splitCommaList(const std::string& text) {
  std::vector<std::string> out;
  std::stringstream stream(text);
  std::string item;
  while (std::getline(stream, item, ',')) {
    if (!item.empty()) {
      out.push_back(item);
    }
  }
  return out;
}

static const char* staticContentType(const std::string& path) {
  const std::string::size_type dot = path.rfind('.');
  const std::string extension = (dot == std::string::npos) ? "" : path.substr(dot);
  if (extension == ".html") {
    return "text/html";
  }
  if (extension == ".js") {
    return "text/javascript";
  }
  if (extension == ".css") {
    return "text/css";
  }
  if (extension == ".svg") {
    return "image/svg+xml";
  }
  if ((extension == ".json") || (extension == ".map")) {
    return "application/json";
  }
  return "application/octet-stream";
}

static bool readWholeFile(const std::string& path, std::string* out) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream.is_open()) {
    return false;
  }
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  *out = buffer.str();
  return true;
}

static std::string sseFrame(const char* event, uint64_t id, const std::string& data) {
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

static std::string errorBody(const std::string& code, const std::string& message) {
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
    uint64_t lastStateSeq = 0U;
    std::chrono::steady_clock::time_point lastHeartbeat{};
  };

  Impl(HttpServerConfig config, SnapshotProvider snapshotProvider, std::shared_ptr<state::ChannelStore> channelStore)
      : config_(std::move(config)),
        snapshotProvider_(std::move(snapshotProvider)),
        channelStore_(std::move(channelStore)) {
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

  bool listen() { return server_.listen(config_.bindAddress.c_str(), static_cast<int>(config_.port)); }

  int32_t bindToPort() {
    if (config_.port == 0) {
      // Port 0 means "any free port", which tests use so they never collide.
      return static_cast<int32_t>(server_.bind_to_any_port(config_.bindAddress.c_str()));
    }
    const bool bound = server_.bind_to_port(config_.bindAddress.c_str(), static_cast<int>(config_.port));
    return bound ? config_.port : -1;
  }

  void serve() { server_.listen_after_bind(); }

  void stop() {
    running_.store(false);
    server_.stop();
  }

 private:
  void registerRoutes() {
    server_.Get("/api/v1/config", [this](const httplib::Request&, httplib::Response& response) {
      const std::vector<std::string> seen =
          config_.seenSpecializationsProvider ? config_.seenSpecializationsProvider() : std::vector<std::string>();
      response.set_content(api::serializeConfig(config_.tickHz, config_.heartbeatMs, config_.maxSessions,
                                                config_.topics, config_.specializationsRegistered, seen),
                           kJsonContentType);
    });

    server_.Get("/api/v1/vehicles", [this](const httplib::Request&, httplib::Response& response) {
      response.set_content(api::serializeVehicleList(*snapshotProvider_()), kJsonContentType);
    });

    server_.Get(R"(/api/v1/vehicles/([^/]+)/snapshot)",
                [this](const httplib::Request& request, httplib::Response& response) {
                  state::VehicleId vehicle;
                  if (!resolveVehicle(request.matches[1].str(), &vehicle)) {
                    response.status = 404;
                    response.set_content(errorBody("vehicle_not_found", "no such vehicle"), kJsonContentType);
                    return;
                  }
                  response.set_content(api::serializeSnapshot(*snapshotProvider_(), vehicle), kJsonContentType);
                });

    server_.Get(R"(/api/v1/vehicles/([^/]+)/stream)",
                [this](const httplib::Request& request, httplib::Response& response) {
                  streamVehicle(request.matches[1].str(), response);
                });

    server_.Get(R"(/api/v1/vehicles/([^/]+)/channels/history)",
                [this](const httplib::Request& request, httplib::Response& response) {
                  serveChannelHistory(request, response);
                });

    server_.Get("/api/v1/health", [this](const httplib::Request&, httplib::Response& response) {
      response.set_content(api::serializeHealth(*snapshotProvider_()), kJsonContentType);
    });

    server_.Get("/healthz", [](const httplib::Request&, httplib::Response& response) {
      response.set_content("{\"status\":\"ok\"}", kJsonContentType);
    });

    if (!config_.corsOrigin.empty()) {
      server_.Options(R"(/api/.*)", [this](const httplib::Request&, httplib::Response& response) {
        response.set_header("Access-Control-Allow-Origin", config_.corsOrigin);
        response.set_header("Access-Control-Allow-Methods", "GET, OPTIONS");
        response.set_header("Access-Control-Allow-Headers", "Content-Type");
        response.status = 204;
      });
    }

    if (!config_.webRoot.empty()) {
      server_.set_mount_point("/", config_.webRoot);

      // Precompressed assets: the frontend build writes .gz siblings, so the
      // daemon serves compression without linking zlib. Runs before routing;
      // /api is never touched (an SSE stream must never be re-encoded).
      server_.set_pre_routing_handler([this](const httplib::Request& request, httplib::Response& response) {
        return serveGzSibling(request, response) ? httplib::Server::HandlerResponse::Handled
                                                 : httplib::Server::HandlerResponse::Unhandled;
      });

      // SPA fallback: a deep link is a client-side route, not a file. Any GET
      // 404 outside /api answers with index.html and lets the router resolve.
      server_.set_error_handler([this](const httplib::Request& request, httplib::Response& response) {
        if ((response.status != 404) || (request.method != "GET") || (request.path.rfind("/api", 0U) == 0U) ||
            (request.path == "/healthz")) {
          return;
        }
        std::string body;
        if (readWholeFile(config_.webRoot + "/index.html", &body)) {
          response.status = 200;
          response.set_header("Cache-Control", "no-cache");
          response.set_content(body, "text/html");
        }
      });
    }

    server_.set_post_routing_handler([this](const httplib::Request& request, httplib::Response& response) {
      const bool isApi = request.path.rfind("/api", 0U) == 0U;
      if (!config_.corsOrigin.empty() && isApi) {
        response.set_header("Access-Control-Allow-Origin", config_.corsOrigin);
      }
      if (!config_.webRoot.empty() && !isApi && (request.method == "GET") && (response.status == 200) &&
          !response.has_header("Cache-Control")) {
        // Vite emits content-hashed filenames under /assets, so immutable is
        // exactly right there; index.html must revalidate on every load.
        const bool hashedAsset = request.path.rfind("/assets/", 0U) == 0U;
        response.set_header("Cache-Control", hashedAsset ? "public, max-age=31536000, immutable" : "no-cache");
      }
    });
  }

  bool serveGzSibling(const httplib::Request& request, httplib::Response& response) {
    if (config_.webRoot.empty() || (request.method != "GET") || (request.path.rfind("/api", 0U) == 0U)) {
      return false;
    }
    if (request.get_header_value("Accept-Encoding").find("gzip") == std::string::npos) {
      return false;
    }
    const std::string relative = (request.path == "/") ? "/index.html" : request.path;
    std::string body;
    if (!readWholeFile(config_.webRoot + relative + ".gz", &body)) {
      return false;
    }
    response.status = 200;
    response.set_header("Content-Encoding", "gzip");
    response.set_header("Vary", "Accept-Encoding");
    const bool hashedAsset = relative.rfind("/assets/", 0U) == 0U;
    response.set_header("Cache-Control", hashedAsset ? "public, max-age=31536000, immutable" : "no-cache");
    response.set_content(body, staticContentType(relative));
    return true;
  }

  void serveChannelHistory(const httplib::Request& request, httplib::Response& response) {
    state::VehicleId vehicle;
    if (!resolveVehicle(request.matches[1].str(), &vehicle)) {
      response.status = 404;
      response.set_content(errorBody("vehicle_not_found", "no such vehicle"), kJsonContentType);
      return;
    }
    if (channelStore_ == nullptr) {
      response.status = 503;
      response.set_content(errorBody("no_channel_store", "channel history unavailable"), kJsonContentType);
      return;
    }

    const std::string idsParam = request.get_param_value("ids");
    std::vector<std::string> ids = splitCommaList(idsParam);
    if (ids.empty()) {
      for (uint32_t i = 0U; i < state::channel::kCount; ++i) {
        ids.push_back(state::channelInfo(i).id);
      }
    }

    const int64_t nowMs = core::wallClockEpochNanos() / 1000000LL;
    int64_t toMs = nowMs;
    int64_t fromMs = 0;
    uint32_t points = kHistoryDefaultPoints;
    bool minMax = true;
    try {
      if (request.has_param("toMs")) {
        toMs = std::stoll(request.get_param_value("toMs"));
      }
      fromMs = request.has_param("fromMs") ? std::stoll(request.get_param_value("fromMs"))
                                           : (toMs - kHistoryDefaultWindowMs);
      if (request.has_param("points")) {
        const int64_t requested = std::stoll(request.get_param_value("points"));
        points = (requested < 1) ? 1U : static_cast<uint32_t>(requested);
      }
    } catch (const std::exception&) {
      response.status = 400;
      response.set_content(errorBody("bad_query", "fromMs/toMs/points must be integers"), kJsonContentType);
      return;
    }
    if (points > kHistoryMaxPoints) {
      points = kHistoryMaxPoints;
    }
    if (request.get_param_value("agg") == "raw") {
      minMax = false;
    }

    std::vector<api::ChannelWindow> windows;
    windows.reserve(ids.size());
    for (const std::string& id : ids) {
      const int32_t index = state::channelIndexOf(id);
      if (index < 0) {
        response.status = 400;
        response.set_content(errorBody("unknown_channel", "unknown channel id: " + id), kJsonContentType);
        return;
      }
      api::ChannelWindow window;
      window.id = id;
      window.sequence = channelStore_->lastSequence(vehicle, static_cast<uint32_t>(index));
      window.samples = channelStore_->copyWindow(vehicle, static_cast<uint32_t>(index), fromMs, toMs);
      windows.push_back(std::move(window));
    }

    response.set_content(api::serializeChannelHistory(vehicle.text(), fromMs, toMs, points, minMax, windows),
                         kJsonContentType);
  }

  bool resolveVehicle(const std::string& text, state::VehicleId* out) const {
    core::Guid id;
    if (!core::Guid::tryParse(text, &id)) {
      return false;
    }
    *out = state::VehicleId(id);
    return true;
  }

  void streamVehicle(const std::string& vehicleText, httplib::Response& response) {
    state::VehicleId vehicle;
    if (!resolveVehicle(vehicleText, &vehicle)) {
      response.status = 404;
      response.set_content(errorBody("vehicle_not_found", "no such vehicle"), kJsonContentType);
      return;
    }

    // no-transform stops intermediaries re-chunking or re-compressing, and
    // X-Accel-Buffering defeats nginx's default response buffering, which is
    // the single most common way an SSE deployment silently breaks.
    response.set_header("Cache-Control", "no-store, no-transform");
    response.set_header("X-Accel-Buffering", "no");
    response.set_header("Connection", "keep-alive");

    // Clamped, not just floored: above 1000 Hz the interval would round to zero
    // and the hello frame's 1000/interval would divide by it.
    const int32_t tickHz = ((config_.tickHz > 0) && (config_.tickHz <= 1000)) ? config_.tickHz : 20;
    const std::chrono::milliseconds interval(1000 / tickHz);
    const int32_t heartbeatMs = config_.heartbeatMs;
    const std::string sessionId = "s_" + std::to_string(sessionCounter_.fetch_add(1U));

    // Per-connection cursor, owned by the content provider closure. It cannot
    // be thread_local: httplib's pool reuses worker threads across
    // connections, so a thread-local cursor would leak one client's position
    // into the next client to land on that thread.
    std::shared_ptr<StreamCursor> cursor = std::make_shared<StreamCursor>();

    response.set_chunked_content_provider(kEventStreamContentType, [this, vehicle, interval, heartbeatMs, sessionId,
                                                                    cursor](size_t offset, httplib::DataSink& sink) {
      static_cast<void>(offset);
      return pumpStream(vehicle, interval, heartbeatMs, sessionId, cursor.get(), sink);
    });
  }

  bool pumpStream(const state::VehicleId& vehicle, std::chrono::milliseconds interval, int32_t heartbeatMs,
                  const std::string& sessionId, StreamCursor* cursor, httplib::DataSink& sink) {
    if (!running_.load()) {
      return false;
    }
    std::shared_ptr<const state::MonitorSnapshot> snapshot = snapshotProvider_();

    if (!sink.is_writable()) {
      return false;
    }

    // First call on this connection: retry hint plus the frame that declares
    // the positional array orders the client binds to. Gated on an explicit
    // flag, not on lastSentSeq == 0 -- sequence 0 is a legitimate value before
    // the store's first flush, and keying off it would re-send hello forever.
    if (!cursor->helloSent) {
      const std::string opening =
          "retry: 2000\n\n" + sseFrame("hello", snapshot->sequence,
                                       api::serializeHello(*snapshot, sessionId,
                                                           static_cast<int32_t>(1000 / interval.count()), heartbeatMs));
      if (!sink.write(opening.data(), opening.size())) {
        return false;
      }
      cursor->helloSent = true;
      cursor->lastSentSeq = snapshot->sequence;
      cursor->lastHealthSeq = snapshot->sequence;
      // The client refetches the snapshot AFTER this hello and that snapshot
      // carries >= this stateSeq, so starting the cursor here cannot skip a
      // state change.
      const auto view = snapshot->vehicleViews.find(vehicle);
      cursor->lastStateSeq = (view != snapshot->vehicleViews.end()) ? view->second->stateSeq : 0U;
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
      const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
      const int64_t sinceBeatMs =
          std::chrono::duration_cast<std::chrono::milliseconds>(now - cursor->lastHeartbeat).count();
      if (sinceBeatMs < static_cast<int64_t>(heartbeatMs)) {
        return true;
      }
      cursor->lastHeartbeat = now;
      const std::string beat = ": hb " + std::to_string(snapshot->generatedEpochNs / 1000000) + "\n\n";
      return sink.write(beat.data(), beat.size());
    }

    std::string payload = sseFrame("tick", snapshot->sequence, api::serializeTick(*snapshot, vehicle));

    // Low-rate state rides behind the tick only when its sequence moved --
    // no deltas, no catch-up: the full small document every time.
    const auto view = snapshot->vehicleViews.find(vehicle);
    if ((view != snapshot->vehicleViews.end()) && (view->second->stateSeq > cursor->lastStateSeq)) {
      payload += sseFrame("state", snapshot->sequence, api::serializeStateDoc(*snapshot, vehicle));
      cursor->lastStateSeq = view->second->stateSeq;
    }

    // Health is a 1 Hz concern, not a 24 Hz one; sending it on the tick path
    // would be 20x waste.
    const uint64_t healthEvery = static_cast<uint64_t>((interval.count() > 0) ? (1000 / interval.count()) : 20);
    if ((snapshot->sequence - cursor->lastHealthSeq) >= healthEvery) {
      payload += sseFrame("health", snapshot->sequence, api::serializeHealth(*snapshot));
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
  std::shared_ptr<state::ChannelStore> channelStore_;
  httplib::Server server_;
  std::atomic<bool> running_{true};
  std::atomic<uint64_t> sessionCounter_{1U};
};

HttpServer::HttpServer(HttpServerConfig config, SnapshotProvider snapshotProvider,
                       std::shared_ptr<state::ChannelStore> channelStore)
    : impl_(new Impl(std::move(config), std::move(snapshotProvider), std::move(channelStore))) {}

HttpServer::~HttpServer() = default;

bool HttpServer::listen() { return impl_->listen(); }

int32_t HttpServer::bindToPort() { return impl_->bindToPort(); }

void HttpServer::serve() { impl_->serve(); }

void HttpServer::stop() { impl_->stop(); }

}  // namespace aegis::http
