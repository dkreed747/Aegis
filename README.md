# Aegis

Web-native mission monitoring console for UMAA vehicles on a CycloneDDS bus.

Aegis 2.0 replaces the 1.0 prototype (a Python/Tkinter GUI X11-forwarded out of
a container, replaying RTI Recording Service SQLite logs) with a C++ backend
that listens directly to UMAA topics and a browser front end that any number of
developers can open at once.

The console is strictly **view-only**. It never commands a vehicle.

## Status

Backend feature-complete for the 2.0 scope: every configured topic decodes
(GlobalPose, Speed, Velocity, ConditionalReport + set, ObjectiveExecution,
the objective pool, SAS status/config), the specialization registry
discovers objective/conditional specializations at RUNTIME from their topic
strings (WaterZone, RouteObjective and CircleObjective handlers registered;
adding one more is a handler pair plus one line — proven, not asserted),
channel rings feed `/channels/history`, DCPSPublication discovery makes QoS
mismatches visible, and `config/aegis.yml` actually drives the daemon.

The React console under `frontend/` is feature-complete for 2.0: offline map
core with ENU graticule, ownship and breadcrumb; five rail modules; the
13-lane channels drawer with a synchronized cursor and history backfill; the
three.js world view on a single WebGL context; drag-drop GeoTIFF overlays
decoded in a worker; and LIVE timeline semantics. It serves from `aegisd` in
the image with SPA fallback and precompressed assets.

RTI SQLite replay is descoped for this phase — the REPLAY switch presents an
explicit no-recordings state over a swappable data-source seam (#4).

## Quick start

```sh
git clone --recurse-submodules https://gitlab.bongo-barley.ts.net/poseidon/c4/aegis.git
cd aegis

cmake --preset amd64-debug && cmake --build --preset amd64-debug
ctest --preset amd64-debug
```

Run the whole console — daemon, synthetic vehicle and web UI — in one line:

```sh
./scripts/dev.sh          # aegisd :8420 + sim + vite dev server, one Ctrl-C
```

Or by hand, no robot required:

```sh
export CYCLONEDDS_URI=file://$PWD/config/cyclonedds-loopback.xml
./build/backend/aegisd --config config/aegis.yml &
./build/backend/aegis-vehicle-sim --domain 0 --rate-hz 24 &

curl -s localhost:8420/api/v1/vehicles
curl -N localhost:8420/api/v1/vehicles/7f3a1c02-9b4e-4d21-a0f5-1122334455aa/stream
curl -s 'localhost:8420/api/v1/vehicles/7f3a1c02-9b4e-4d21-a0f5-1122334455aa/channels/history?ids=sog'
```

Before every commit:

```sh
git ls-files '*.cpp' '*.hpp' | grep -vE '^(third-party|umaa-cpp)/' | xargs clang-format -i
```

Two things developers get wrong:

- **Every preset shares `build/`** (a CLAUDE.md rule), so switching presets
  means `rm -rf build` first.
- **`CYCLONEDDS_URI` is unset by default in the dev container**, which means
  DDS multicasts on every interface. Always point it at
  `config/cyclonedds-loopback.xml` locally or you will discover — and be
  discovered by — everything else on the LAN or tailnet.

## Testing

```sh
ctest --preset amd64-debug              # everything
ctest --preset amd64-debug -L unit      # inner loop: no DDS, no sockets
ctest --preset amd64-debug -L dds       # loopback CycloneDDS integration

# DDS timing bugs are intermittent; a single green run proves little.
ctest --preset amd64-debug -L dds --repeat until-fail:20
```

| Target | Label | Needs |
| --- | --- | --- |
| `aegis-model-test` | `unit` | nothing |
| `aegis-config-test` | `unit` | nothing |
| `aegis-umaa-test` | `unit;umaa` | UMAA types only, no DDS |
| `aegis-dds-test` | `dds;integration` | loopback CycloneDDS |

Frontend: `cd frontend && npm run test:unit` (vitest, no backend needed).

## Deployment

```sh
# Console plus a synthetic vehicle, for testing the deployment itself
docker compose -f deploy/docker-compose.yml --profile sim up --build

# Console only, against a real bus
AEGIS_DOMAIN_ID=0 docker compose -f deploy/docker-compose.yml up --build
```

Then open `http://<host>:8420/api/v1/vehicles`.

### Running the console off the robot

The single image above serves both the API and the web console on 8420. A second
image, `ci/Dockerfile.console`, serves the console from nginx and reverse-proxies
`/api` to an aegisd elsewhere — so the console can run on one or more ground
stations while the daemon stays on the vehicle.

```sh
# Console container on :8080, proxying to a host-networked aegisd on :8420
docker compose -f deploy/docker-compose.yml --profile console up --build

# Point it somewhere else
AEGIS_API_UPSTREAM=192.168.1.40:8420 \
  docker compose -f deploy/docker-compose.yml --profile console up
```

The proxy keeps the browser on a single origin, so `EventSource` failures mean
what they say. Cross-origin instead would make a misconfigured `--cors-origin`
indistinguishable from the robot being out of range, since `onerror` gives an
opaque event for both — the exact condition this split exists to handle.

The split is opt-in and additive: the daemon image keeps its web root, and
existing single-container deployments are unaffected. Pass `--no-www` to aegisd
to make it API-only once a console container is serving the UI.

`AEGIS_API_UPSTREAM` must resolve **at nginx start** — a literal `proxy_pass`
host is resolved once, at config load. `host.docker.internal` (via the
`extra_hosts` mapping in the compose file) and a bare IP both qualify. The robot
being unreachable is fine: the name still resolves, requests 502, and the console
shows `NO COMMS`.

**Networking is the thing to get right.** DDS discovery does not work through
Docker's default bridge — SPDP relies on multicast, which the bridge does not
forward. The compose file uses `network_mode: host`, which is the supported
configuration; the alternative is explicit unicast `<Peers>` in
`config/cyclonedds-container.xml` with `AllowMulticast` off. Bridge networking
with multicast is not a supported combination.

### Verifying the image without a container runtime

The dev container has **no `CAP_SYS_ADMIN` in its capability bounding set**, so
no namespace can be created and therefore no container runtime works — docker,
podman and buildah alike, with or without sudo. Building `ci/Dockerfile` is
CI-only until the dev container is rebuilt with `--cap-add SYS_ADMIN` (plus
`--device /dev/fuse` for a non-`vfs` storage driver).

Two scripts cover most of the gap locally:

```sh
scripts/stage-runtime.sh              # install prefix + .so closure, run under env -i
sudo scripts/verify-runtime-rootfs.sh # skopeo-pull the real ubi-minimal base,
                                      # assemble the rootfs, chroot in, run aegisd
```

`verify-runtime-rootfs.sh` is the faithful one: `CAP_SYS_CHROOT` *is* available
and skopeo needs no runtime, so it validates the same things CI's
`verify:runtime` and `verify:e2e` jobs do — complete library closure against a
genuinely minimal base, config present, and the whole DDS → REST → SSE path
working. It caught two bugs the build could not: transitive dependencies of
`liblog4cxx` being unresolvable (fixed with an `ld.so.conf.d` entry, since
`DT_RUNPATH` is not inherited transitively), and the e2e script depending on a
`python3` that ubi-minimal does not ship.

## Layout

| Path | Contents |
| --- | --- |
| `frontend/` | React + TypeScript console (Vite); served by `aegisd` in production |
| `backend/include/aegis/<group>/` | Public headers; groups `core, config, state, health, dds, umaa, api, http` |
| `backend/src/<group>/` | Implementations, mirroring the header tree |
| `backend/apps/aegisd/` | The daemon |
| `backend/tools/clients/` | `aegis-vehicle-sim`, the synthetic vehicle |
| `backend/test/`, `backend/test-utils/` | GTest suites and shared mocks |
| `third-party/` | Vendored, hash-pinned; never formatted or linted |
| `config/` | Topic table, QoS profiles, CycloneDDS and log4cxx configs |
| `ci/`, `deploy/`, `scripts/` | Image build, compose, developer scripts |
| `umaa-cpp/` | Submodule: UMAA helpers, consumed via `add_subdirectory` |

## Architecture notes

**Aegis writes its own CycloneDDS readers rather than using umaa-cpp's.** A
monitor has to answer which topics are live, how many writers each has and when
one goes away — all listener and discovery facts that the poll-based
`ReaderBase` model cannot express. `aegis::dds::ListeningReader` wires a real
`DataReaderListener` and keeps `matchedWriterCount` and `aliveWriterCount`
separate, because a hung-but-discovered writer and a QoS mismatch are different
faults that must look different in the UI.

**`on_data_available` never calls `take()`.** Cyclone invokes it synchronously
on the triggering thread while holding the reader's object lock — including a
local writer's own thread, since same-process delivery is inline. Taking there
deadlocks. The callbacks only record status and signal; the dispatch thread
takes and decodes.

**`aegis-model` links no DDS and no UMAA**, enforced by the linker rather than
by convention, so most logic is testable in milliseconds with no bus.

See `CLAUDE.md` for the binding coding standards.
