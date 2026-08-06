# Aegis

Web-native mission monitoring console for UMAA vehicles on a CycloneDDS bus.

Aegis 2.0 replaces the 1.0 prototype (a Python/Tkinter GUI X11-forwarded out of
a container, replaying RTI Recording Service SQLite logs) with a C++ backend
that listens directly to UMAA topics and a browser front end that any number of
developers can open at once.

The console is strictly **view-only**. It never commands a vehicle.

## Status

Backend walking skeleton. `GlobalPoseReportType` flows end to end — DDS
listener → decoder → state store → REST + SSE — with topic health, per-vehicle
partitioning and a synthetic vehicle for testing. The frontend, the remaining
topics, the objective/conditional specialization registry and RTI SQLite replay
are not built yet.

## Quick start

```sh
git clone --recurse-submodules https://gitlab.bongo-barley.ts.net/poseidon/c4/aegis.git
cd aegis

cmake --preset amd64-debug && cmake --build --preset amd64-debug
ctest --preset amd64-debug
```

Run the console against a synthetic vehicle, no robot required:

```sh
export CYCLONEDDS_URI=file://$PWD/config/cyclonedds-loopback.xml
./build/backend/aegisd --port 8420 --domain 0 &
./build/backend/aegis-vehicle-sim --domain 0 --rate-hz 24 &

curl -s localhost:8420/api/v1/vehicles
curl -N localhost:8420/api/v1/vehicles/7f3a1c02-9b4e-4d21-a0f5-1122334455aa/stream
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
| `aegis-umaa-test` | `unit;umaa` | UMAA types only, no DDS |
| `aegis-dds-test` | `dds;integration` | loopback CycloneDDS |

## Deployment

```sh
# Console plus a synthetic vehicle, for testing the deployment itself
docker compose -f deploy/docker-compose.yml --profile sim up --build

# Console only, against a real bus
AEGIS_DOMAIN_ID=0 docker compose -f deploy/docker-compose.yml up --build
```

Then open `http://<host>:8420/api/v1/vehicles`.

**Networking is the thing to get right.** DDS discovery does not work through
Docker's default bridge — SPDP relies on multicast, which the bridge does not
forward. The compose file uses `network_mode: host`, which is the supported
configuration; the alternative is explicit unicast `<Peers>` in
`config/cyclonedds-container.xml` with `AllowMulticast` off. Bridge networking
with multicast is not a supported combination.

Docker is **not** available inside the dev container, so `ci/Dockerfile` is
built only in CI. `scripts/stage-runtime.sh` reproduces the runtime prefix
locally and runs the binary under a scrubbed environment, which catches most
missing-shared-object problems without Docker.

## Layout

| Path | Contents |
| --- | --- |
| `backend/include/aegis/<group>/` | Public headers; groups `core, state, health, dds, umaa, api, http` |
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
