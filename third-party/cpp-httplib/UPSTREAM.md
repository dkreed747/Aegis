# cpp-httplib

| | |
| --- | --- |
| Upstream | https://github.com/yhirose/cpp-httplib |
| Version | v0.52.0 |
| Source | https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.52.0/httplib.h |
| SHA-256 | `4b4453dc2261b8304e377526f4a45e3ed175913d1e718c65f06530a11a92dd27` |
| License | MIT (see `LICENSE`) |
| Patches | none -- verbatim copy |

## Why

REST + SSE server for the backend API. Header-only, no build system, and already
the sanctioned choice in `CLAUDE.md`, which documents `new_task_queue`'s raw
pointer as the project's one ownership carve-out.

## Build configuration

Compiled with **no** `CPPHTTPLIB_ZLIB_SUPPORT` (gzip is opt-in at `httplib.h:512`
and there are no zlib headers in this image -- frontend assets are pre-compressed
at build time instead) and **no** `CPPHTTPLIB_OPENSSL_SUPPORT` for now. OpenSSL
3.5.5 and its headers are present, so enabling TLS later is a flag, not a
re-architecture.

## Load-bearing details

- Routing order is `pre_routing_handler` -> static file handler -> route
  handlers (`httplib.h:12734-12744`). The SPA fallback therefore registers a
  catch-all `Get(".*")` **last** and provably cannot shadow a real `/api/` route.
- `Response::set_chunked_content_provider` (`:1743`) with
  `ContentProviderWithoutLength = std::function<bool(size_t, DataSink&)>` (`:1437`)
  is the SSE mechanism. `DataSink::write` / `is_writable` (`:1401-1414`) are how a
  dead peer is detected.
- Thread-per-connection: each open SSE stream owns one worker thread for its
  lifetime. Default pool is `max(8, hw_concurrency - 1)` elastic to 4x
  (`:161-169`); Aegis sets it explicitly to `maxSessions + 8`.

## Updating

Download the new `httplib.h` and `LICENSE` at the target tag, record the version
and SHA-256 above, and re-check the four line references in "Load-bearing
details" -- they are cited in `backend/src/http/` comments.
