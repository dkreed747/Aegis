# Handoff: completing Aegis 2.0

> **STATUS 2026-08-06 — largely completed on branch `aegis-2.0-completion`.**
> Sections 2–4 and 8 below describe the state BEFORE that work and are kept
> as history. What changed since:
>
> - **Backend is feature-complete for the 2.0 scope**: every configured topic
>   decodes; `config/aegis.yml` drives the daemon; channel rings feed
>   `/channels/history`; DCPSPublication discovery makes
>   `WRITER_PRESENT_NOT_MATCHED` real; the **specialization registry** (§4)
>   exists exactly as specified — WaterZone, RouteObjective and
>   CircleObjective handlers registered, unknown topics surfaced as
>   `decoded:false`, and the acceptance test executed: the third
>   specialization landed as one handler pair + one registerHandler line +
>   one CMake line, with ZERO frontend changes.
> - **The frontend exists**: React 19 + Vite + MapLibre 6 + uPlot + three
>   0.185 under `frontend/`, serving from `aegisd` in the image (SPA
>   fallback + precompressed assets). ~200 unit tests plus a Playwright
>   suite riding recorded wire fixtures.
> - **Decisions taken** (user, 2026-08-06): clang-format 120 cols; replay
>   DESCOPED this phase (REPLAY shows an explicit no-recordings state over
>   the swappable DataSource seam — §7 Q3's sample recording is still wanted
>   for the future implementation); Surge/Sway/Heave = derived body-frame
>   with a 100 ms pairing guard; "Heading °T" = attitude.yaw only.
> - §6's hard-won knowledge remains true and load-bearing; one addition: on
>   Cyclone 11, writer-side key-only serdata creation (dispose) for a type
>   corrupts later full-sample writes of that type in-process — see
>   `SpecializationSpine_dds_test.cpp` and the session memory.
> - Still open from §7: sample RTI recording (replay), real GeoTIFFs, 3D
>   reference screenshots (visual sign-off pending), vehicle display-name
>   aliases, real-capture verification of the source.parentID association.

You are picking up Aegis 2.0 mid-build. The backend walking skeleton is done,
verified and shipping through CI. **The frontend does not exist at all**, and
most of the backend's topic coverage is still missing.

Your job is to produce an implementation plan for the rest, then build it.

---

## 1. Read these first, in this order

| Path | Why |
| --- | --- |
| `CLAUDE.md` | **Binding** coding standards. Not advisory. Read every line. |
| `docs/design/README.md` | The UI specification. Exact tokens, panels, interactions, px values. The frontend is judged against this. |
| `docs/design/Aegis Console v3.dc.html` | The hi-fi design. Inspect for exact values; do not ship it. |
| `docs/design/PROVENANCE.md` | What the design bundle contains, and the three.js port hazards. |
| `README.md` | Build, test, run, deploy. Includes the two things developers get wrong. |
| `backend/include/aegis/dds/ListeningReader.hpp` | The threading contract that everything DDS depends on. |

There is also a prior full-project plan at
`/home/dev/.claude/plans/get-excited-because-today-unified-wilkes.md`. It
contains the original architecture, the API design and the milestone breakdown.
**Treat it as input, not gospel** — parts of it were superseded during
implementation (see §5).

---

## 2. What exists and is verified

Backend, ~4,500 lines across 55 files, 83 tests green in both build types.

```
UMAA GlobalPoseReportType  ->  ListeningReader (real DDS listener)
                           ->  GlobalPoseDecoder  ->  IStateSink
                           ->  StateStore (coalesced, copy-on-write snapshots)
                           ->  SnapshotSerializer (hand-rolled JsonWriter)
                           ->  HttpServer (cpp-httplib: REST + SSE)
```

| Piece | State |
| --- | --- |
| `aegis-model` lib | `core`, `state`, `health`, `api`. **Links no DDS and no UMAA**, enforced by the linker. |
| `aegis-ingest` lib | `dds`, `umaa`. Listener-driven reader, QoS catalog, pose decoder. |
| `aegis-http` lib | cpp-httplib behind a pimpl. REST + SSE + healthcheck. |
| `aegisd` | The daemon. |
| `aegis-vehicle-sim` | Synthetic UMAA vehicle flying a slow circle. Lets you work with no robot. |
| CI | lint → test (both build types) → package → Kaniko image → verify → publish. **Image build confirmed working.** |
| Deployment | `deploy/docker-compose.yml`, `--profile sim` for console + synthetic vehicle. |

Endpoints live today: `GET /api/v1/config`, `/vehicles`,
`/vehicles/{id}/snapshot`, `/vehicles/{id}/stream` (SSE), `/api/v1/health`,
`/healthz`.

Run it:

```sh
export CYCLONEDDS_URI=file://$PWD/config/cyclonedds-loopback.xml
cmake --preset amd64-debug && cmake --build --preset amd64-debug
./build/backend/aegisd --port 8420 --domain 0 &
./build/backend/aegis-vehicle-sim --domain 0 --rate-hz 24 &
curl -s localhost:8420/api/v1/vehicles
```

---

## 3. What does NOT exist

**The entire frontend.** `frontend/` is an empty directory. No framework, no
build, no components, nothing. This is the bulk of the remaining work and the
reason this handoff exists.

**Backend gaps:**

- Only `GlobalPoseReportType` is decoded. Speed, Velocity, ConditionalReport
  (+ its large set), ObjectiveExecutionStatus, RouteObjective (+ its large
  list), SASStatus and SASConfig are all in `config/aegis.yml` but nothing
  reads them.
- **The specialization registry does not exist.** This is the user's headline
  architectural requirement — see §4.
- No channel ring buffers, so the 13 sparkline channels have no data source and
  `/channels/history` does not exist.
- No builtin-topic discovery reader, so `WRITER_PRESENT_NOT_MATCHED` can never
  actually trigger (the liveness state exists and is tested, but nothing feeds
  it a discovered-writer count).
- No config loading. `config/aegis.yml` is shipped and installed but `aegisd`
  ignores it entirely — the topic list is hardcoded in `main.cpp`.
- No replay. The RTI SQLite reader is not started; SQLite is not vendored (see
  `third-party/sqlite/UPSTREAM.md` for the verified hash and fetch commands).

---

## 4. The headline requirement — do not treat this as a feature

The user's words:

> "I would like to architect Aegis in a way that adding new specializations and
> how they render on the map for objectives/conditionals to be easy in the
> future if we decide to add our search objective to Aegis."

This is the spine of the design, not a nice-to-have. It is achievable because
UMAA already models it, which I verified in the installed headers:

- `UMAA::MM::BaseType::ObjectiveType` has a `specializationTopic_` **string**
  field (`ObjectiveType.hpp:49`), alongside `specializationID_` and
  `specializationTimestamp_`.
- `UMAA::MM::Conditional::ConditionalType` has the same
  (`ConditionalType.hpp:32`).

So the set of specializations is a **runtime property of the bus**, discovered
from a string, not a compile-time property of Aegis. `ConditionalType` declares
19 specializations and `ObjectiveType` declares 13, so "just hardcode the two we
use" breaks on the third.

What to build:

1. A `SpecializationRegistry` keyed by the topic string. On first sight of an
   unseen `specializationTopic`, lazily create a typed reader for it.
2. A **normalized render model** every specialization decodes into — geometry
   (polygon / ellipse / polyline / point), style hint, label, ceiling/floor,
   and key/value detail rows. The frontend renders *this*, never a UMAA type.
3. An **unregistered specialization must still reach the UI** as a
   known-but-undecoded entity carrying its name, id and raw topic string. A
   debugging console that silently hides topics it does not understand is worse
   than useless to its primary audience.
4. A matching frontend renderer registry keyed by the same topic string, whose
   default renderer draws the normalized geometry generically. A registered
   entry only overrides styling and labels.

**The acceptance test for the whole design:** adding a second specialization
end to end must touch one new backend file plus one registry line, and one
frontend entry — nothing else. Prove it by actually doing it, not by asserting
it.

Ground truth for the geometry, verified in the IDL:

- `WaterZoneConditionalType.zone` is a `sequence<ShapeVariantType, 16>` — a
  **vector** of shapes, not one. A single-polygon model is wrong on the first
  real multi-shape zone.
- `ShapeVariantType` is a 2-way union: `PolygonVariantType` (`lineKind` +
  ≤128 `GeoPosition2D`) and `EllipseVariantType` (center, direction,
  semiMajor, semiMinor).
- Ceiling and floor are `ElevationVariantType`, a **5-way** union over
  `{AltitudeAGL, AltitudeASF, AltitudeGeodetic, AltitudeMSL, Depth}`. This is
  exactly what produces the design's `"0 m depth"` versus `"2 m above floor"`,
  so carry `{value, referenceFrame}` on the wire and format in the frontend.
  The other three arms must render sensibly, not crash.
- `RouteObjectiveTypeWaypointsListElement` has an `@optional nextElementID` —
  waypoint order is a **linked list on the wire, not an array index**. The
  backend must walk it and emit an already-ordered array, handling a broken or
  cyclic chain. Get this wrong and "WP3 is next" is silently wrong.

---

## 5. Decisions already locked with the user — do not relitigate

| Decision | Value |
| --- | --- |
| Transport | REST + Server-Sent Events over vendored cpp-httplib. **Not** WebSocket, **not** Zenoh (absent from the container, no Rust toolchain, and the browser path needs a router + plugin). |
| Replay source | RTI Recording Service SQLite, **JSON serializer**: one table per topic, each row has an `rti_json_sample` JSON string plus source/reception timestamps. No CDR decoding needed. |
| Topic scope for 2.0 | 3 SA services (GlobalPose, Speed, Velocity), ConditionalReport + constraint control, SAS/SEM sensor topics, objectives. **Dropped: CTDStatus, GPSFix, CommsLink, BatteryStatus** — locally-added extras, not Aegis 2.0. |
| Header layout | `backend/include/aegis/<group>/Name.hpp`, guards `AEGIS_<GROUP>_<NAME>_HPP_`, namespace `aegis::<group>`. |
| GeoTIFF | In-browser decode (`geotiff.js` in a Web Worker). Not backend tiling — the file is on the developer's laptop and the backend must stay write-free. |
| Access control | None. Trusted network. |

Frontend stack was left to the implementer. The prior plan argues for React +
TypeScript + Vite, MapLibre GL (empty style = fully offline), uPlot for the 13
sparkline lanes (its `uPlot.sync` gives the shared cursor for free), three.js,
Phosphor icons, plain CSS custom properties. That reasoning is in the plan file
and is sound, but it is yours to confirm or override.

---

## 6. Hard-won knowledge — this will cost you days to rediscover

### DDS

**`on_data_available` must never call `take()`.** Cyclone invokes it
synchronously on the triggering thread while holding the reader's object lock —
including a local writer's own thread, because same-process delivery is inline
(`dds_write` → `deliver_locally_allinsync` → `dds_reader_data_available_cb`).
Taking there self-deadlocks and hangs the publishing thread with it. The
callbacks record status and signal; the dispatch thread takes and decodes. This
cost a gdb stack dump to find. `ListeningReader.hpp` documents it.

**Never drain "until quiescent".** `while (drainAll() > 0)` never terminates
under a continuously publishing writer, which freezes the snapshot and the
staleness evaluation. Bounded to 8 passes per tick.

**Health counters must accumulate in callbacks, never be polled.** ddscxx
resets a communication status *before* invoking its listener
(`TDataReader.hpp:1549-1554`), so a later `sample_lost_status()` read returns an
already-consumed value. umaa-cpp's `getHealthInfo()` polls exactly those.

**Keep `matchedWriterCount` and `aliveWriterCount` separate.** Matched means
discovery plus QoS compatibility succeeded; alive means the writer is asserting
liveliness. A hung-but-discovered writer and a QoS mismatch are different faults
and must look different in the UI. umaa-cpp collapses them into one field.

**QoS: request the weakest thing you can tolerate.** Requesting anything
stronger than a writer offers means the reader silently never matches and the
tool reports a healthy topic as dead. See `QosCatalog.hpp` for the table and the
reasoning per policy — in particular VOLATILE by default, because
TRANSIENT_LOCAL matches only TRANSIENT_LOCAL writers.

**`CYCLONEDDS_URI` is unset by default in this container**, meaning multicast on
every interface. Always point it at `config/cyclonedds-loopback.xml` locally.

### Bugs in `umaa-cpp` to route around

- `arlcore::umaa::hashNumericGuid` (`UmaaUtils.cpp:71`) computes
  `hash ^= byte << (8 * i % sizeof(size_t))`. `%` binds tighter than `<<`, so
  the shift is always 0 and every GUID collapses into 256 buckets. Use
  `aegis::core::hashGuid`.
- `arlcore::DataRingBuffer::front(uint32_t)` has the same precedence defect and
  can throw `out_of_range`.
- **`UMAA_LOG_INFO`/`WARN`/`ERROR` publish a `LogReportType` onto the DDS bus**
  and lazily create a participant to do it. `LargeSet.h` and `LargeList.h` call
  them on *normal* paths. A view-only monitor must never write to the bus it
  observes — when you wire up large collections, force a trace-only redefinition
  via `-include` before those headers.

### Config, CI and packaging

- **An XML comment cannot contain `--`.** Two config files were malformed this
  way, and CycloneDDS does not fail loudly — it falls back to defaults, so DDS
  was silently multicasting on every interface while appearing configured.
  `lint:xml` in CI exists solely for this.
- **`DT_RUNPATH` is not inherited by transitive dependencies** (unlike the older
  `DT_RPATH`). `liblog4cxx`'s own deps were unresolvable in the runtime image
  even though they were present in `/opt/aegis/lib64`. Fixed with an
  `ld.so.conf.d` entry plus `ldconfig`.
- **The runtime image has no `git` and no `python3`.** Jobs running in it need
  `GIT_STRATEGY: none`, and scripts running in it must be shell + grep only.
- **`git safe.directory`** must be set or every job using `git ls-files` fails
  with "dubious ownership".
- **This container has no `CAP_SYS_ADMIN`**, so no container runtime works —
  docker, podman and buildah alike, with or without sudo. Use
  `sudo scripts/verify-runtime-rootfs.sh` to validate the runtime image via
  skopeo + chroot instead. It has already caught two real bugs.

### UMAA type facts worth not rediscovering

- Angles are **radians** (`Measurements.idl`: `RollAngle`, `CourseTrueNorth`,
  etc. all `units=Radian`). The console shows degrees.
- `Orientation3DNEDType` wraps each axis in its own struct, so it is
  `attitude().roll().roll()`, not `attitude().roll()`.
- `GlobalPoseReportType` carries **both** `course` and `attitude.yaw`. They
  differ by the crab angle. The design's "Heading °T" is currently bound to
  `attitude.yaw` and `course` is carried separately — **confirm this with the
  user** (open question below).
- Altitude for a UUV is `altitudeASF` (above sea **floor**), not `altitudeAGL`.
- `depth`, `altitudeASF`, `speedOverGround`, `speedThroughWater` are all
  `@optional`. Absent must render as an em dash, never as a plausible zero. In
  positional SSE arrays absent slots must be `null`, not omitted, or every later
  index shifts.
- **Surge/Sway/Heave do not exist in UMAA 6.0.0.**
  `VelocityReportType::velocity()` is `Velocity3DPlatformNEDType` whose members
  are `northSpeed_`, `eastSpeed_`, `downSpeed_` — geographic NED despite
  "Platform" in the name. Body-frame values must be *computed* by rotating NED
  through the attitude, which requires pairing two topics with different
  timestamps. **This is open question #1.**
- Every UMAA *Report* type carries `@key IdentifierType source`, so per-vehicle
  partitioning is exact and free. But specializations are keyed by
  `specializationReferenceID` alone and large-collection elements by
  `(setID, elementID)` — neither carries a vehicle, so the association must be
  resolved through the source-keyed report that references them.
- UMAA has **no vehicle display name**. The store derives `UUV-<first 4 hex>`;
  real names must come from config.

---

## 7. Open questions to put to the user before or during planning

1. **Surge/Sway/Heave.** Do they want true body-frame velocity (rotate NED by
   attitude, with a staleness guard on the pairing), or did the design mean
   North/East/Down relabelled? This blocks the channel work and is a one-line
   answer.
2. **Heading vs Course.** The design says "Heading °T". Confirm it means
   `attitude.yaw`, and ask whether `course` deserves its own readout.
3. **A sample RTI recording.** Replay cannot be built without one — the exact
   table naming and the `rti_json_sample` field layout are unverified. Ask for
   a 30-second capture.
4. **2–3 real GeoTIFF files.** Codec (LERC and JPEG2000 need plugin decoders)
   and CRS determine whether `geotiff.js` works out of the box.
5. **Reference screenshots of the 3D scene** in both themes. The three.js port
   crosses color-management and light-unit changes, so it *will* drift, and
   without references "does this look right" is unanswerable.
6. **Where the vehicle display name comes from** — a UMAA topic, or config?
7. **`.clang-format` column limit.** `CLAUDE.md` binds the project to the
   canonical file, which is bare Google → **80 columns**, while the `umaa-cpp`
   submodule uses 120. 80 is already awkward against UMAA type names. This was
   raised and not yet answered; changing it later reformats the whole tree.

---

## 8. What to produce

A plan covering, at minimum:

1. **Frontend from zero** — stack choice with justification against "must work
   fully offline" and "must resize gracefully at any viewport"; directory
   layout; the four config-driven extension points the design calls for
   (modules, channels, objectives, data sources); the transport client and its
   reconnect state machine; how LIVE and REPLAY present as the same component
   tree over a swapped data source; and the three.js port.
2. **Backend breadth** — the remaining topics, the specialization registry,
   channel ring buffers and `/channels/history`, builtin-topic discovery,
   and actually loading `config/aegis.yml`.
3. **The contract between them.** The frontend must not block on live DDS.
   Freeze the JSON schema and provide a mock/replay source early — the existing
   `aegis-vehicle-sim` plus a recorded SSE capture gets you most of the way.
4. **Replay**, gated on getting a sample `.db`.
5. **Milestones** with an explicit definition of done each, and a checkpoint
   that proves the specialization extension point by exercising it.

Follow the workflow in `CLAUDE.md`: explore, plan, then code with tests, then
`cmake --preset amd64-debug` → `ctest --preset amd64-debug` → clang-format.

Two habits that paid off repeatedly and are worth keeping:

- **Gate on build success explicitly.** `ctest` will happily run a stale binary
  when the build failed, and report green. That happened twice.
- **Run DDS tests repeatedly** (`ctest -L dds --repeat until-fail:20`). Every
  DDS bug found so far was intermittent; a single green run proves very little.
