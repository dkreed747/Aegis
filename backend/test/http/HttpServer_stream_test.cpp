#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "aegis/test/WaitFor.hpp"
#include "http/HttpServerFixture.hpp"

//! \brief Reads an SSE stream on a background thread until a predicate holds.
//!
//! The stream never ends on its own, so every test here states what it is
//! waiting FOR and gives up at an assertion rather than at the ctest timeout.
class StreamReader {
 public:
  StreamReader(const HttpServerHarness& harness, const std::string& path) {
    thread_ = std::thread([this, &harness, path]() {
      std::unique_ptr<httplib::Client> cli = harness.client(3);
      cli->Get(path.c_str(), [this](const char* data, size_t length) {
        const std::scoped_lock<std::mutex> lock(mutex_);
        body_.append(data, length);
        return !stop_.load();
      });
      finished_.store(true);
    });
  }

  ~StreamReader() {
    stop_.store(true);
    if (thread_.joinable()) {
      thread_.join();
    }
  }

  StreamReader(const StreamReader&) = delete;
  StreamReader& operator=(const StreamReader&) = delete;

  std::string body() const {
    const std::scoped_lock<std::mutex> lock(mutex_);
    return body_;
  }

  bool finished() const { return finished_.load(); }

  bool waitForBody(const std::string& needle,
                   std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)) const {
    return aegis::test::waitFor([this, &needle]() { return body().find(needle) != std::string::npos; }, timeout);
  }

  static uint32_t count(const std::string& haystack, const std::string& needle) {
    uint32_t seen = 0U;
    std::string::size_type at = haystack.find(needle);
    while (at != std::string::npos) {
      ++seen;
      at = haystack.find(needle, at + needle.size());
    }
    return seen;
  }

 private:
  mutable std::mutex mutex_;
  std::string body_;
  std::atomic<bool> stop_{false};
  std::atomic<bool> finished_{false};
  std::thread thread_;
};

static std::string streamPath() { return "/api/v1/vehicles/" + aegis::test::testVehicleText() + "/stream"; }

TEST(HttpServerStreamTest, UnknownVehicleStreamIs404) {
  // GIVEN: a running server
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: a stream is opened for something that is not a GUID
  const httplib::Result result = harness.client()->Get("/api/v1/vehicles/nope/stream");

  // THEN: 404 rather than an open stream that never speaks
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 404);
  EXPECT_NE(result->body.find("vehicle_not_found"), std::string::npos);
}

TEST(HttpServerStreamTest, StreamOpensWithRetryHintThenHello) {
  // GIVEN: a running server
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: a client opens the stream
  StreamReader reader(harness, streamPath());
  ASSERT_TRUE(reader.waitForBody("event: hello")) << "no hello frame: " << reader.body();

  // THEN: the retry hint precedes hello, and hello declares both wire orders
  const std::string body = reader.body();
  const std::string::size_type retryAt = body.find("retry: 2000");
  const std::string::size_type helloAt = body.find("event: hello");
  ASSERT_NE(retryAt, std::string::npos);
  EXPECT_LT(retryAt, helloAt);
  EXPECT_NE(body.find("\"channelOrder\""), std::string::npos);
  EXPECT_NE(body.find("\"poseOrder\""), std::string::npos);
  EXPECT_NE(body.find("\"heave\""), std::string::npos);
  EXPECT_NE(body.find("\"ageMs\""), std::string::npos);
}

//! The source comment says sequence 0 is a legitimate value, so hello is gated
//! on an explicit flag; keying off lastSentSeq would re-send hello forever.
TEST(HttpServerStreamTest, HelloIsSentExactlyOnceWhenSequenceNeverAdvances) {
  // GIVEN: a snapshot whose sequence never changes
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: the stream is held open well past several tick intervals
  StreamReader reader(harness, streamPath());
  ASSERT_TRUE(reader.waitForBody("event: hello"));
  ASSERT_FALSE(aegis::test::waitFor([&reader]() { return StreamReader::count(reader.body(), "event: hello") > 1U; },
                                    std::chrono::milliseconds(600)));

  // THEN: exactly one hello was ever sent
  EXPECT_EQ(StreamReader::count(reader.body(), "event: hello"), 1U);
}

TEST(HttpServerStreamTest, TickFramesFollowAsTheSequenceAdvances) {
  // GIVEN: a provider whose snapshot sequence advances on every call
  std::atomic<uint64_t> sequence{1U};
  aegis::http::HttpServerConfig config = testConfig();
  HttpServerHarness harness(config, aegis::http::HttpServer::SnapshotProvider([&sequence]() {
                              aegis::state::MonitorSnapshot snapshot = aegis::test::makeSnapshot(true);
                              snapshot.sequence = sequence.fetch_add(1U);
                              return std::make_shared<const aegis::state::MonitorSnapshot>(snapshot);
                            }));

  // WHEN: the stream is read
  StreamReader reader(harness, streamPath());

  // THEN: tick frames arrive and carry the positional channel array
  ASSERT_TRUE(reader.waitForBody("event: tick")) << reader.body();
  EXPECT_NE(reader.body().find("\"c\":["), std::string::npos);
}

TEST(HttpServerStreamTest, HeartbeatFiresOnAnIdleStream) {
  // GIVEN: a static snapshot and a deliberately short heartbeat
  aegis::http::HttpServerConfig config = testConfig();
  config.heartbeatMs = 100;
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: the stream idles past the heartbeat interval
  StreamReader reader(harness, streamPath());

  // THEN: keep-alive comments appear, so an idle stream is not mistaken for dead
  EXPECT_TRUE(reader.waitForBody(": hb")) << reader.body();
}

TEST(HttpServerStreamTest, HeartbeatIsSuppressedWhileDataFlows) {
  // GIVEN: a short heartbeat but a sequence that advances every tick
  std::atomic<uint64_t> sequence{1U};
  aegis::http::HttpServerConfig config = testConfig();
  config.heartbeatMs = 100;
  HttpServerHarness harness(config, aegis::http::HttpServer::SnapshotProvider([&sequence]() {
                              aegis::state::MonitorSnapshot snapshot = aegis::test::makeSnapshot(true);
                              snapshot.sequence = sequence.fetch_add(1U);
                              return std::make_shared<const aegis::state::MonitorSnapshot>(snapshot);
                            }));

  // WHEN: ticks flow for several heartbeat periods
  StreamReader reader(harness, streamPath());
  ASSERT_TRUE(reader.waitForBody("event: tick"));
  ASSERT_FALSE(aegis::test::waitFor([&reader]() { return reader.body().find(": hb") != std::string::npos; },
                                    std::chrono::milliseconds(500)));

  // THEN: no keep-alive comment was emitted -- data is its own liveness proof
  EXPECT_EQ(reader.body().find(": hb"), std::string::npos);
}

//! The shutdown-deadlock guard: stop() must break open streams, or serve()
//! never returns and the daemon hangs on SIGTERM.
TEST(HttpServerStreamTest, StopTerminatesOpenStreams) {
  // GIVEN: a server with a stream held open
  HttpServerHarness harness(testConfig(), sharedSnapshot());
  StreamReader reader(harness, streamPath());
  ASSERT_TRUE(reader.waitForBody("event: hello"));

  // WHEN: the server is stopped
  harness.shutdown();

  // THEN: the client side observes end-of-stream promptly
  EXPECT_TRUE(aegis::test::waitFor([&reader]() { return reader.finished(); }, std::chrono::milliseconds(5000)));
}

//! httplib reuses pool workers across connections, so a thread_local cursor
//! would leak one client's position into the next client on that thread.
TEST(HttpServerStreamTest, StreamCursorIsPerConnectionNotPerThread) {
  // GIVEN: a small pool, so worker reuse across connections is near-certain
  aegis::http::HttpServerConfig config = testConfig();
  config.maxSessions = 1;
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: one stream runs to hello and closes, then a second opens
  {
    StreamReader first(harness, streamPath());
    ASSERT_TRUE(first.waitForBody("event: hello"));
  }
  StreamReader second(harness, streamPath());

  // THEN: the second connection gets its own hello
  EXPECT_TRUE(second.waitForBody("event: hello")) << second.body();
}
