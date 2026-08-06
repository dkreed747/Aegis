#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <string>

#include "http/HttpServerFixture.hpp"

//! \brief A throwaway web root, so the suite needs no fixture files in the repo.
class StaticWebRoot : public ::testing::Test {
 protected:
  void SetUp() override {
    root_ = std::string(::testing::TempDir()) + "/aegis-web-" + std::to_string(::getpid()) + "-" +
            ::testing::UnitTest::GetInstance()->current_test_info()->name();
    ASSERT_EQ(::system(("mkdir -p " + root_ + "/assets").c_str()), 0);
    write(root_ + "/index.html", "<!doctype html><title>Aegis</title>");
    write(root_ + "/assets/app-abc123.js", "console.log('plain');");
    // The frontend build writes .gz siblings; the daemon serves them directly
    // so it never links zlib. Content differs so the test can tell them apart.
    write(root_ + "/assets/app-abc123.js.gz", "GZIPPED-BYTES");
  }

  void TearDown() override { ASSERT_EQ(::system(("rm -rf " + root_).c_str()), 0); }

  static void write(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    ASSERT_TRUE(out.is_open()) << "cannot write " << path;
    out << content;
  }

  aegis::http::HttpServerConfig configWithWebRoot() {
    aegis::http::HttpServerConfig config = testConfig();
    config.webRoot = root_;
    return config;
  }

  std::string root_;
};

TEST_F(StaticWebRoot, IndexServesFromWebRoot) {
  // GIVEN: a server with a web root
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: the root is fetched
  const httplib::Result result = harness.client()->Get("/");

  // THEN: index.html comes back
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("<title>Aegis</title>"), std::string::npos);
}

TEST_F(StaticWebRoot, DeepLinkFallsBackToIndexHtml) {
  // GIVEN: a server with a web root
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: a client-side route with no matching file is requested
  const httplib::Result result = harness.client()->Get("/some/client/route");

  // THEN: index.html is served so the router can resolve it
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("<title>Aegis</title>"), std::string::npos);
  EXPECT_EQ(result->get_header_value("Cache-Control"), "no-cache");
}

//! Guards a nasty regression class: if /api ever fell through to the SPA, a
//! broken endpoint would return HTML with status 200 and the client would
//! parse markup as JSON.
TEST_F(StaticWebRoot, ApiPathsDoNotFallBackToTheSpa) {
  // GIVEN: a server with a web root
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: a nonexistent API path is requested
  const httplib::Result result = harness.client()->Get("/api/v1/does-not-exist");

  // THEN: it 404s and returns no HTML
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 404);
  EXPECT_EQ(result->body.find("<title>Aegis</title>"), std::string::npos);
}

TEST_F(StaticWebRoot, HealthzDoesNotFallBackToTheSpa) {
  // GIVEN: a server with a web root
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: the health probe is requested
  const httplib::Result result = harness.client()->Get("/healthz");

  // THEN: it answers JSON, not the SPA
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("\"status\":\"ok\""), std::string::npos);
}

TEST_F(StaticWebRoot, GzSiblingServedWhenAcceptEncodingAllows) {
  // GIVEN: an asset with a precompressed sibling
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: it is fetched with gzip accepted
  const std::string response = rawGet(harness.port(), "/assets/app-abc123.js", "Accept-Encoding: gzip\r\n");

  // THEN: the .gz sibling is what comes back, labelled and Vary-tagged
  ASSERT_FALSE(response.empty());
  EXPECT_NE(response.find("200 OK"), std::string::npos);
  EXPECT_NE(response.find("Content-Encoding: gzip"), std::string::npos);
  EXPECT_NE(response.find("Vary: Accept-Encoding"), std::string::npos);
  EXPECT_NE(response.find("GZIPPED-BYTES"), std::string::npos);
}

TEST_F(StaticWebRoot, GzSiblingSkippedWithoutAcceptEncoding) {
  // GIVEN: an asset with a precompressed sibling
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: it is fetched by a client that does not accept gzip
  const std::string response = rawGet(harness.port(), "/assets/app-abc123.js", "Accept-Encoding: identity\r\n");

  // THEN: the plain file is served instead
  ASSERT_FALSE(response.empty());
  EXPECT_NE(response.find("200 OK"), std::string::npos);
  EXPECT_EQ(response.find("Content-Encoding: gzip"), std::string::npos);
  EXPECT_NE(response.find("console.log('plain');"), std::string::npos);
  EXPECT_EQ(response.find("GZIPPED-BYTES"), std::string::npos);
}

//! An SSE stream must never be re-encoded, so the precompressed path has to
//! stay away from /api even when the client offers gzip.
TEST_F(StaticWebRoot, GzSiblingNeverServedForApiPaths) {
  // GIVEN: a server with a web root, and gzip on offer
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: an API document is fetched with gzip accepted
  const std::string response = rawGet(harness.port(), "/api/v1/config", "Accept-Encoding: gzip\r\n");

  // THEN: it is served uncompressed
  ASSERT_FALSE(response.empty());
  EXPECT_NE(response.find("200 OK"), std::string::npos);
  EXPECT_EQ(response.find("Content-Encoding: gzip"), std::string::npos);
}

TEST_F(StaticWebRoot, HashedAssetsAreImmutableAndIndexRevalidates) {
  // GIVEN: a server with a web root
  HttpServerHarness harness(configWithWebRoot(), sharedSnapshot());

  // WHEN: a content-hashed asset and the index are fetched
  const httplib::Result asset =
      harness.client()->Get("/assets/app-abc123.js", httplib::Headers{{"Accept-Encoding", "identity"}});
  const httplib::Result index = harness.client()->Get("/");

  // THEN: the hashed asset is cached forever, the index never is
  ASSERT_TRUE(asset);
  ASSERT_TRUE(index);
  EXPECT_EQ(asset->get_header_value("Cache-Control"), "public, max-age=31536000, immutable");
  EXPECT_EQ(index->get_header_value("Cache-Control"), "no-cache");
}

//! An API-only daemon is the whole basis of the split deployment: the console
//! container serves the SPA, this one serves data.
TEST(HttpServerStaticTest, EmptyWebRootDisablesStaticServingEntirely) {
  // GIVEN: a server with no web root
  HttpServerHarness harness(testConfig(), sharedSnapshot());

  // WHEN: the root and a deep link are requested
  const httplib::Result root = harness.client()->Get("/");
  const httplib::Result deep = harness.client()->Get("/some/client/route");

  // THEN: both 404, while the API still answers
  ASSERT_TRUE(root);
  ASSERT_TRUE(deep);
  EXPECT_EQ(root->status, 404);
  EXPECT_EQ(deep->status, 404);
  const httplib::Result api = harness.client()->Get("/api/v1/config");
  ASSERT_TRUE(api);
  EXPECT_EQ(api->status, 200);
}

//! CORS on an API-only daemon must still be stamped, or a console served from
//! another origin cannot read it. The post-routing handler is deliberately
//! outside the web-root block for exactly this reason.
TEST(HttpServerStaticTest, CorsIsStampedWithNoWebRoot) {
  // GIVEN: an API-only server with a CORS origin
  aegis::http::HttpServerConfig config = testConfig();
  config.corsOrigin = "https://console.example";
  HttpServerHarness harness(config, sharedSnapshot());

  // WHEN: an API document is fetched
  const httplib::Result result = harness.client()->Get("/api/v1/vehicles");

  // THEN: the origin is echoed even though nothing static is served
  ASSERT_TRUE(result);
  EXPECT_EQ(result->get_header_value("Access-Control-Allow-Origin"), "https://console.example");
}
