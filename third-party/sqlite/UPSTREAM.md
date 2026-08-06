# SQLite amalgamation

| | |
| --- | --- |
| Upstream | https://sqlite.org/download.html |
| Version | 3.53.4 |
| Source | https://sqlite.org/2026/sqlite-amalgamation-3530400.zip |
| Archive size | 2946650 bytes |
| Archive SHA3-256 | `628a44cfe82c66aed1ccbbe85a562d2e33ebe64b3288981ed76285612227934e` |
| License | Public domain |
| Patches | none |
| Vendored yet | **No.** See below. |

Note the hash is **SHA3-256**, which is what sqlite.org publishes. A plain
`sha256sum` will not match; verify with
`python3 -c "import hashlib,sys; print(hashlib.sha3_256(open(sys.argv[1],'rb').read()).hexdigest())"`.

## Not vendored yet -- deliberately

The replay reader (milestone 6) is the only consumer, and it does not exist
yet. The amalgamation is ~10 MB of C, which is permanent weight in git history,
so it is fetched when the code that needs it lands rather than now.

Everything needed to vendor it reproducibly is recorded above. To do so:

```sh
cd third-party/sqlite
curl -sSLO https://sqlite.org/2026/sqlite-amalgamation-3530400.zip
python3 -c "import hashlib,sys; d=open('sqlite-amalgamation-3530400.zip','rb').read(); \
  assert hashlib.sha3_256(d).hexdigest() == \
  '628a44cfe82c66aed1ccbbe85a562d2e33ebe64b3288981ed76285612227934e', 'hash mismatch'; \
  print('verified')"
unzip -j sqlite-amalgamation-3530400.zip '*/sqlite3.c' '*/sqlite3.h' '*/sqlite3ext.h'
rm sqlite-amalgamation-3530400.zip
```

Then add `C` to the root `project(... LANGUAGES ...)` list and the build flags
below to the replay target.

## Why it will be vendored rather than found

This image has **no SQLite development files** -- only the runtime
`/usr/lib64/libsqlite3.so.0.8.6`. There is no `sqlite3.h`, no `sqlite3ext.h`, and
no `sqlite3.pc`, so `find_package`/`pkg_check_modules` cannot work. The
amalgamation is the upstream-recommended way to embed SQLite and it pins the
version, which matters because Aegis reads third-party recording files.

That is the only reason the root project will need `LANGUAGES CXX C`; it
declares `LANGUAGES CXX` today.

## Build configuration

Compiled directly into `libaegis-replay.so` as a private source -- no separate
target, so nothing can leak into `INTERFACE_LINK_LIBRARIES` or the export set,
and no second `libsqlite3` appears on the system.

```
SQLITE_THREADSAFE=2          # multi-thread: one connection per thread
SQLITE_OMIT_LOAD_EXTENSION
SQLITE_DQS=0
SQLITE_DEFAULT_MEMSTATUS=0
SQLITE_OMIT_DEPRECATED
SQLITE_MAX_EXPR_DEPTH=0
SQLITE_LIKE_DOESNT_MATCH_BLOBS
```

`SQLITE_THREADSAFE=2` is chosen deliberately: it means each connection is owned
by exactly one thread, which is precisely cpp-httplib's thread-per-connection
model. Aegis opens **one read-only connection per replay session**, owned by that
session's SSE worker thread, so independent per-developer scrub cursors are not
something the design builds -- they are what this arrangement already gives.

## Updating

Re-download the amalgamation zip, verify size and SHA3-256 against sqlite.org,
extract the three files, and update the table above.
