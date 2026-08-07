#!/usr/bin/env bash
# Aegis observing the autopilot project over DDS.
#
# This is the first time Aegis meets a publisher that was not written for it,
# so the assertions below encode what autopilot actually does rather than what
# aegis-vehicle-sim does. Read scripts/interop/README.md before changing them.
#
#   scripts/interop/run-autopilot.sh [--domain N] [--port N] [--console-port N]
#                                    [--phase telemetry|zones|mission|all]
#                                    [--keep-alive] [--www DIR]
#                                    [--autopilot-dir DIR]
#
# For the usability pass, serve the console from the daemon and leave it up:
#   (cd frontend && npm run build)
#   scripts/interop/run-autopilot.sh --keep-alive --www frontend/dist
#   # then open http://127.0.0.1:8478/
set -uo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

DOMAIN=78
PORT=8478
CONSOLE_PORT=8081
PHASE=all
KEEP_ALIVE=0
WEB_ROOT=""
AUTOPILOT_DIR="${AUTOPILOT_DIR:-/workspace/projects/autopilot}"

while [ $# -gt 0 ]; do
  case "$1" in
    --domain) DOMAIN="$2"; shift 2 ;;
    --port) PORT="$2"; shift 2 ;;
    --console-port) CONSOLE_PORT="$2"; shift 2 ;;
    --phase) PHASE="$2"; shift 2 ;;
    --keep-alive) KEEP_ALIVE=1; shift ;;
    --www) WEB_ROOT="$2"; shift 2 ;;
    --autopilot-dir) AUTOPILOT_DIR="$2"; shift 2 ;;
    *) echo "unknown flag: $1" >&2; exit 2 ;;
  esac
done

# Safe to wire into CI on machines with no peer checkout: skip, do not fail.
if [ ! -x "${AUTOPILOT_DIR}/build/autopilot" ]; then
  echo "SKIP: ${AUTOPILOT_DIR}/build/autopilot not found."
  echo "SKIP: build it with: cd ${AUTOPILOT_DIR} && cmake --preset amd64-debug && cmake --build --preset amd64-debug"
  exit 0
fi
if [ ! -x "${AEGIS_ROOT}/build/backend/aegisd" ]; then
  echo "SKIP: ${AEGIS_ROOT}/build/backend/aegisd not found. Build aegis first." >&2
  exit 0
fi

WORK="$(mktemp -d)"
trap 'cleanup; [ "${KEEP_ALIVE}" -eq 0 ] && rm -rf "${WORK}"' EXIT INT TERM

preflight "${PORT}" "${CONSOLE_PORT}"

# One loopback URI for both processes. Aegis's copy and autopilot's are
# equivalent; using Aegis's keeps the harness free of a peer-path dependency.
export CYCLONEDDS_URI="file://${AEGIS_ROOT}/config/cyclonedds-loopback.xml"

# Autopilot has no --domain flag; it reads dds.domain_id from YAML. domain_id
# appears exactly once, so the anchored sed is safe. ConfigKeyRegistry rejects
# unknown keys, so do not add any.
sed 's/^  domain_id: 0$/  domain_id: '"${DOMAIN}"'/' \
  "${AUTOPILOT_DIR}/config/autopilot.yaml" > "${WORK}/autopilot.yaml"
grep -q "domain_id: ${DOMAIN}" "${WORK}/autopilot.yaml" || {
  echo "could not patch domain_id into the autopilot config" >&2; exit 1; }

BASE="http://127.0.0.1:${PORT}/api/v1"
CONSOLE="http://127.0.0.1:${CONSOLE_PORT}"
NAV_ID="$(sed -n 's/^  nav_source_id: *"\([^"]*\)".*/\1/p' "${WORK}/autopilot.yaml" | head -1)"
# head -1 matters: the config carries a second platform_id under `console:`,
# which identifies mission_console as a remote operator, not the vehicle.
PLATFORM_ID="$(sed -n 's/^  platform_id: *"\([^"]*\)".*/\1/p' "${WORK}/autopilot.yaml" | head -1)"
ZERO_GUID="00000000-0000-0000-0000-000000000000"

echo "interop: domain=${DOMAIN} aegisd=${PORT} console=${CONSOLE_PORT}"
echo "interop: config nav_source_id=${NAV_ID} platform_id=${PLATFORM_ID}"

section "starting autopilot + its mission console"
# env 'domain-id=N': umaa-cpp's Logger reads that hyphenated variable, and
# without it the LogReport writer joins domain 0 and spams whoever is there.
# It cannot be exported -- the name is not a valid shell identifier.
( cd "${AUTOPILOT_DIR}/build" && \
  startBg env "domain-id=${DOMAIN}" ./autopilot "${WORK}/autopilot.yaml" \
    > "${WORK}/autopilot.log" 2>&1 ) >/dev/null
( cd "${AUTOPILOT_DIR}/build" && \
  startBg env "domain-id=${DOMAIN}" ./tools/mission_console "${WORK}/autopilot.yaml" "${CONSOLE_PORT}" web \
    > "${WORK}/console.log" 2>&1 ) >/dev/null

if ! waitForUrl "${CONSOLE}/api/state" 60; then
  echo "autopilot console never came up; logs:" >&2
  tail -20 "${WORK}/autopilot.log" "${WORK}/console.log" >&2
  exit 1
fi
pass "autopilot and mission_console are up on domain ${DOMAIN}"

section "starting aegisd"
# --www turns --keep-alive into a browsable console against real autopilot
# data, which is what the usability pass needs. Serving the built SPA from the
# daemon also exercises the SPA-fallback and precompressed-asset paths.
WWW_ARGS=()
if [ -n "${WEB_ROOT}" ]; then
  if [ ! -f "${WEB_ROOT}/index.html" ]; then
    echo "--www ${WEB_ROOT} has no index.html (cd frontend && npm run build)" >&2
    exit 2
  fi
  WWW_ARGS=(--www "${WEB_ROOT}")
  echo "  serving the console from ${WEB_ROOT}"
fi
startBg "${AEGIS_ROOT}/build/backend/aegisd" \
  --config "${AEGIS_ROOT}/config/aegis.yml" --bind 127.0.0.1 --port "${PORT}" --domain "${DOMAIN}" \
  "${WWW_ARGS[@]}" \
  > "${WORK}/aegisd.log" 2>&1 >/dev/null
if ! waitForUrl "http://127.0.0.1:${PORT}/healthz" 60; then
  echo "aegisd never came up; log:" >&2
  tail -20 "${WORK}/aegisd.log" >&2
  exit 1
fi
pass "aegisd is up"

section "A. telemetry reaches Aegis"
sleep 3
VEHICLES="$(curl -sf "${BASE}/vehicles")"

# Discover rather than assume. Which GUID identifies the vehicle depends on
# whether the publisher stamps source.parentID: with it, the platform_id; without
# it, the nav service's own id. An operator reads this list the same way.
NAV_ID="$(sed -n 's/.*"id":"\([0-9a-f-]*\)".*/\1/p' <<< "${VEHICLES}" | head -1)"
echo "  discovered vehicle: ${NAV_ID}"

[ -n "${NAV_ID}" ]; check "A1 a vehicle was discovered" $?

VCOUNT="$(countOf "${VEHICLES}" '"id":')"
[ "${VCOUNT}" -eq 1 ]; check "A2 exactly one vehicle before any zone (saw ${VCOUNT})" $?

grep -q '"status":"ACTIVE"' <<< "${VEHICLES}"; check "A3 status is ACTIVE" $?

# The nil GUID is UMAA's "unset", never a real vehicle.
! grep -q "\"id\":\"${ZERO_GUID}\"" <<< "${VEHICLES}"
check "A3b no all-zero phantom vehicle" $?

SNAP="$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")"
for key in lat lon hdgTrue course depth alt roll pitch ageMs; do
  grep -q "\"${key}\"" <<< "${SNAP}" || grep -q '"p":\[' <<< "${SNAP}"
done
grep -q '"pose"' <<< "${SNAP}"; check "A4 snapshot carries a pose block" $?

AGE="$(jsonNumber "${SNAP}" ageMs)"
[ -n "${AGE}" ] && [ "${AGE%.*}" -le 200 ]; check "A5 pose ageMs=${AGE} within 200 ms of a 20 Hz source" $?

# Autopilot publishes pose at 20 Hz but only INTEGRATES position once a setpoint
# exists. Assert the stationary case first so this is codified, not rediscovered.
LAT1="$(jsonNumber "${SNAP}" lat)"
sleep 2
LAT2="$(jsonNumber "$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")" lat)"
[ "${LAT1}" = "${LAT2}" ]; check "A6a uncommanded vehicle does not move (lat ${LAT1})" $?

curl -sf -X POST "${CONSOLE}/api/vector" -H 'Content-Type: application/json' \
  -d '{"heading_deg":45,"speed_mps":2.0,"elev_value_m":8,"elev_frame":"depth"}' >/dev/null 2>&1
check "A6b drive command accepted" $?
sleep 3
LAT3="$(jsonNumber "$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")" lat)"
[ "${LAT3}" != "${LAT2}" ]; check "A6c pose advances once commanded (${LAT2} -> ${LAT3})" $?

HEALTH="$(curl -sf "${BASE}/health")"
for topic in GlobalPose Speed Velocity; do
  grep -q "\"${topic}\"" <<< "${HEALTH}"; check "A7 ${topic} present in health" $?
done
! grep -q '"incompatibleQos"' <<< "${HEALTH}"; check "A8 no QoS incompatibility reported" $?

section "B. the 13 channels"
CHAN="$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")"
CARRAY="$(sed -n 's/.*"c":\[\([^]]*\)\].*/\1/p' <<< "${CHAN}")"
echo "  c[] = ${CARRAY}"
NULLS="$(countOf "${CARRAY}" 'null')"
# stw is the only legitimately-null channel: SpeedDecoder guards on
# speedThroughWater().has_value() and autopilot only sets speedOverGround.
[ "${NULLS}" -le 1 ]; check "B1 at most one null channel (stw); saw ${NULLS}" $?

HIST="$(curl -sf "${BASE}/vehicles/${NAV_ID}/channels/history?ids=sog,yaw,depth&points=100")"
grep -q '"id":"sog"' <<< "${HIST}"; check "B2 channel history returns sog" $?

if [ "${PHASE}" = "zones" ] || [ "${PHASE}" = "all" ]; then
  section "C. push a zone and watch vehicle identity"
  curl -sf -X POST "${CONSOLE}/api/constraints" -H 'Content-Type: application/json' -d '{
    "type":"keep_in","name":"Interop OpArea",
    "polygon":[[38.99,-76.51],[39.02,-76.51],[39.02,-76.48],[38.99,-76.48]],
    "ceiling_m":0.0,"ceiling_frame":"depth","floor_m":50.0,"floor_frame":"depth"}' \
    > "${WORK}/keepin.json" 2>/dev/null
  check "C0a keep-in constraint accepted" $?
  curl -sf -X POST "${CONSOLE}/api/constraints" -H 'Content-Type: application/json' -d '{
    "type":"keep_out","name":"Interop Hazard",
    "polygon":[[39.03,-76.47],[39.04,-76.47],[39.04,-76.46],[39.03,-76.46]],
    "ceiling_m":0.0,"ceiling_frame":"depth","floor_m":50.0,"floor_frame":"depth"}' \
    > "${WORK}/keepout.json" 2>/dev/null
  check "C0b keep-out constraint accepted" $?

  sleep 4
  VEHICLES2="$(curl -sf "${BASE}/vehicles")"
  echo "  vehicles after zones: ${VEHICLES2}"
  VCOUNT2="$(countOf "${VEHICLES2}" '"id":')"

  if grep -q "\"id\":\"${ZERO_GUID}\"" <<< "${VEHICLES2}"; then
    echo "  >> DEFECT REPRODUCED: zones landed on the all-zero phantom vehicle."
    echo "  >> autopilot leaves source.parentID unset; Aegis reads it as the vehicle."
    PHANTOM_SNAP="$(curl -sf "${BASE}/vehicles/${ZERO_GUID}/snapshot")"
    grep -q 'Interop OpArea' <<< "${PHANTOM_SNAP}"
    check "C1 (pre-fix) zones decoded onto the phantom" $?
    NAV_SNAP="$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")"
    ! grep -q 'Interop OpArea' <<< "${NAV_SNAP}"
    check "C2 (pre-fix) the moving vehicle has no zones" $?
  else
    [ "${VCOUNT2}" -eq 1 ]; check "C1 (post-fix) still exactly one vehicle" $?
    NAV_SNAP="$(curl -sf "${BASE}/vehicles/${NAV_ID}/snapshot")"
    grep -q 'Interop OpArea' <<< "${NAV_SNAP}"
    check "C2 (post-fix) zones attached to the moving vehicle" $?
    grep -q '"styleHint":"keepOut"' <<< "${NAV_SNAP}"
    check "C3 (post-fix) keep-out style survived the decode" $?
  fi
fi

section "D. topics autopilot never publishes"
HEALTH2="$(curl -sf "${BASE}/health")"
for topic in ObjectiveExecution ObjectivePool SASStatus SASConfig; do
  if grep -q "\"${topic}\"" <<< "${HEALTH2}"; then
    pass "D ${topic} still listed (operator can see Aegis is asking for it)"
  else
    fail "D ${topic} vanished from the health table"
  fi
done
# NOTE: unlike ci/scripts/e2e-smoke.sh, a LogReport row here is EXPECTED --
# autopilot uses live UMAA_LOG_*. Aegis only suppresses its own.
grep -q 'LogReport' <<< "${HEALTH2}" && echo "  note: LogReport row present, as expected under autopilot"
TOTAL="$(jsonNumber "${HEALTH2}" total)"
echo "  note: health total=${TOTAL} (the aegis sim yields roughly 12)"

section "E. SSE cadence"
timeout 3 curl -sN "${BASE}/vehicles/${NAV_ID}/stream" > "${WORK}/sse.txt" 2>/dev/null
HELLOS="$(countOf "$(cat "${WORK}/sse.txt")" '^event: hello')"
TICKS="$(grep -c '^event: tick' "${WORK}/sse.txt" || true)"
grep -q 'retry: 2000' "${WORK}/sse.txt"; check "E1 retry hint present" $?
[ "${HELLOS}" -eq 1 ]; check "E2 exactly one hello (saw ${HELLOS})" $?
[ "${TICKS}" -ge 40 ]; check "E3 >=40 ticks in 3 s at 20 Hz (saw ${TICKS})" $?

if [ "${KEEP_ALIVE}" -eq 1 ]; then
  echo
  echo "--keep-alive: leaving the stack running."
  echo "  aegis api      : ${BASE}"
  echo "  autopilot cons : ${CONSOLE}"
  echo "  work dir       : ${WORK}"
  echo "  vehicle        : ${NAV_ID}"
  echo "Press Ctrl-C to tear down."
  while true; do sleep 3600; done
fi

summary
