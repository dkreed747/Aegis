#!/usr/bin/env bash
#
# End-to-end smoke test, run INSIDE the built runtime image.
#
# Starts aegisd and the synthetic vehicle on a private DDS domain, then asserts
# the full path works: UMAA sample -> listener-driven reader -> decoder ->
# state store -> REST document -> SSE stream. This is the job that would have
# caught the listener deadlock, the drain livelock and the queue race, all of
# which produced a process that looked alive but served nothing.
#
# Deliberately uses only grep/sed and the shell. The runtime image is
# ubi-minimal and has no python3, and adding one to serve a smoke test would
# defeat the point of a lean runtime.

set -euo pipefail

BIN="${AEGIS_BIN:-/opt/aegis/bin}"
PORT="${AEGIS_TEST_PORT:-8420}"
DOMAIN="${AEGIS_TEST_DOMAIN:-77}"
VEHICLE="7f3a1c02-9b4e-4d21-a0f5-1122334455aa"
BASE="http://127.0.0.1:${PORT}/api/v1"
WORK="$(mktemp -d)"

cleanup() {
  kill "${SIM_PID:-}" "${AEGISD_PID:-}" 2>/dev/null || true
  wait 2>/dev/null || true
  rm -rf "${WORK}"
}
trap cleanup EXIT

fail() {
  echo "FAIL: $*" >&2
  echo "--- aegisd ---" >&2; tail -30 "${WORK}/aegisd.log" 2>/dev/null >&2 || true
  echo "--- sim ---"    >&2; tail -30 "${WORK}/sim.log"    2>/dev/null >&2 || true
  exit 1
}

# Pulls a numeric JSON field: jsonNumber <file> <key>
jsonNumber() {
  grep -o "\"$2\":[-0-9.]*" "$1" | head -1 | cut -d: -f2
}

# Pulls a string JSON field: jsonString <file> <key>
jsonString() {
  grep -o "\"$2\":\"[^\"]*\"" "$1" | head -1 | cut -d: -f2 | tr -d '"'
}

echo "== starting aegisd on domain ${DOMAIN}, port ${PORT}"
"${BIN}/aegisd" --bind 127.0.0.1 --port "${PORT}" --domain "${DOMAIN}" \
  > "${WORK}/aegisd.log" 2>&1 &
AEGISD_PID=$!

echo "== starting synthetic vehicle"
"${BIN}/aegis-vehicle-sim" --domain "${DOMAIN}" --rate-hz 24 \
  > "${WORK}/sim.log" 2>&1 &
SIM_PID=$!

echo "== waiting for the vehicle to be discovered"
discovered=0
for _ in $(seq 1 60); do
  if curl -sf --max-time 2 "${BASE}/vehicles" 2>/dev/null | grep -q "${VEHICLE}"; then
    discovered=1
    break
  fi
  sleep 0.5
done
[ "${discovered}" -eq 1 ] || fail "vehicle never appeared"
echo "   ok: vehicle discovered"

echo "== snapshot carries pose and a LIVE topic with a matched writer"
curl -sf --max-time 5 "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/snap.json" \
  || fail "snapshot request failed"

grep -q '"v":1' "${WORK}/snap.json" || fail "snapshot missing api version"
for key in '"lat"' '"lon"' '"hdgTrue"' '"depth"' '"alt"' '"ageMs"'; do
  grep -q "${key}" "${WORK}/snap.json" || fail "snapshot missing ${key}"
done
# Contract v1 additions: the latest-channels array, the state sequence and the
# low-rate state blocks ride inside the snapshot document.
for key in '"c":\[' '"stateSeq"' '"features"' '"payloads"' '"configured"'; do
  grep -q "${key}" "${WORK}/snap.json" || fail "snapshot missing ${key}"
done
# The first 1 Hz SAS report can land after the first pose, so give the payload
# a few extra polls rather than racing it.
sasSeen=0
for _ in $(seq 1 20); do
  if curl -sf --max-time 2 "${BASE}/vehicles/${VEHICLE}/snapshot" 2>/dev/null > "${WORK}/snap.json" \
     && grep -q '"state":"ACTIVE"' "${WORK}/snap.json"; then
    sasSeen=1
    break
  fi
  sleep 0.5
done
[ "${sasSeen}" -eq 1 ] || fail "SAS payload never went ACTIVE in the snapshot"
grep -q '"liveness":"LIVE"' "${WORK}/snap.json" \
  || fail "GlobalPose is not LIVE: $(cat "${WORK}/snap.json")"

writers="$(jsonNumber "${WORK}/snap.json" writers)"
samples="$(jsonNumber "${WORK}/snap.json" samples)"
discovered="$(jsonNumber "${WORK}/snap.json" discoveredWriters)"
[ "${writers:-0}" -ge 1 ] || fail "expected >=1 matched writer, got '${writers}'"
[ "${samples:-0}" -gt 0 ] || fail "expected >0 samples, got '${samples}'"
# DCPSPublication discovery must see the sim's writer independently of
# reader-side matching; zero here means the inventory is not wired.
[ "${discovered:-0}" -ge 1 ] || fail "expected >=1 discovered writer, got '${discovered}'"
grep -q 'LogReport' "${WORK}/snap.json" && fail "a LogReport writer is on the bus: the monitor is publishing"
echo "   ok: LIVE, writers=${writers}, samples=${samples}, discovered=${discovered}"

echo "== pose advances between snapshots"
curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/a.json" || fail "snapshot A failed"
sleep 1
curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/b.json" || fail "snapshot B failed"
first="$(jsonNumber "${WORK}/a.json" lat)"
second="$(jsonNumber "${WORK}/b.json" lat)"
[ -n "${first}" ] && [ -n "${second}" ] || fail "could not read latitude"
[ "${first}" != "${second}" ] || fail "pose did not change (${first}); the pipeline is stalled"
echo "   ok: ${first} -> ${second}"

echo "== SSE stream delivers hello, ticks with channels, and state events"
timeout 3 curl -sN "${BASE}/vehicles/${VEHICLE}/stream" > "${WORK}/sse.txt" || true
hello="$(grep -c '^event: hello' "${WORK}/sse.txt" || true)"
ticks="$(grep -c '^event: tick' "${WORK}/sse.txt" || true)"
states="$(grep -c '^event: state' "${WORK}/sse.txt" || true)"
beats="$(grep -c '^: hb' "${WORK}/sse.txt" || true)"
echo "   hello=${hello} ticks=${ticks} states=${states} heartbeats=${beats}"
[ "${hello}" -eq 1 ] || fail "expected exactly one hello frame, got ${hello}"
[ "${ticks}" -ge 20 ] || fail "expected >=20 ticks in 3s, got ${ticks}"
# The sim reports SAS status at 1 Hz, so at least one low-rate state event
# must ride the stream in a 3 s window.
[ "${states}" -ge 1 ] || fail "expected >=1 state event in 3s, got ${states}"
grep -q '"c":\[' "${WORK}/sse.txt" || fail "tick frames missing the c[] channel array"
# Heartbeats must NOT fire while data is flowing; if they do, the cadence has
# regressed back to one keep-alive comment per tick.
[ "${beats}" -eq 0 ] || fail "heartbeats fired while data flowed"

echo "== the specialization spine decodes the sim's water zones"
zonesSeen=0
for _ in $(seq 1 20); do
  if curl -sf --max-time 2 "${BASE}/vehicles/${VEHICLE}/snapshot" 2>/dev/null > "${WORK}/zones.json" \
     && grep -q '"decoded":true' "${WORK}/zones.json" \
     && grep -q '"styleHint":"keepIn"' "${WORK}/zones.json" \
     && grep -q '"type":"polygon"' "${WORK}/zones.json" \
     && grep -q '"type":"ellipse"' "${WORK}/zones.json" \
     && grep -q 'OpArea Alpha' "${WORK}/zones.json"; then
    zonesSeen=1
    break
  fi
  sleep 0.5
done
[ "${zonesSeen}" -eq 1 ] || fail "decoded water-zone features never reached the snapshot"
echo "   ok: OpArea Alpha (polygon, keep-in) + ellipse keep-out decoded"

echo "== the objectives path joins pool, execution and route"
objectiveSeen=0
for _ in $(seq 1 20); do
  if curl -sf --max-time 2 "${BASE}/vehicles/${VEHICLE}/snapshot" 2>/dev/null > "${WORK}/obj.json" \
     && grep -q '"state":"EXECUTING"' "${WORK}/obj.json" \
     && grep -q 'Survey Route Alpha' "${WORK}/obj.json" \
     && grep -q '"type":"polyline"' "${WORK}/obj.json" \
     && grep -q '"label":"WP5"' "${WORK}/obj.json"; then
    objectiveSeen=1
    break
  fi
  sleep 0.5
done
[ "${objectiveSeen}" -eq 1 ] || fail "the EXECUTING route objective never composed"
echo "   ok: Survey Route Alpha EXECUTING with an ordered 5-waypoint route"

echo "== channel history returns bucketed samples"
curl -sf --max-time 5 "${BASE}/vehicles/${VEHICLE}/channels/history?ids=sog&points=100" \
  > "${WORK}/hist.json" || fail "channels/history request failed"
grep -q '"min":\[' "${WORK}/hist.json" || fail "history missing min buckets"
grep -q '"id":"sog"' "${WORK}/hist.json" || fail "history missing the requested channel"

echo "== config declares the topic table"
curl -sf --max-time 5 "${BASE}/config" > "${WORK}/config.json" || fail "config request failed"
grep -q '"topics":\[' "${WORK}/config.json" || fail "config missing topics[]"
# Every 2.0-scope topic now has a compiled decoder; the supported flag itself
# is the contract (a future unsupported entry must carry supported:false).
grep -q '"supported":' "${WORK}/config.json" || fail "config topics missing the supported flag"
grep -q '"registered":\[' "${WORK}/config.json" || fail "config missing specializations.registered"

if [ -n "${AEGIS_WEB_ROOT:-}" ] && [ -f "${AEGIS_WEB_ROOT}/index.html" ]; then
  echo "== the SPA serves from the daemon, deep links included"
  curl -sf --max-time 5 "http://127.0.0.1:${PORT}/" | grep -qi "<title>Aegis" \
    || fail "index.html did not serve from the web root"
  # A client-side route must fall back to index.html, not 404.
  curl -sf --max-time 5 "http://127.0.0.1:${PORT}/some/client/route" | grep -qi "<title>Aegis" \
    || fail "deep link did not fall back to the SPA"
  echo "   ok: SPA + deep-link fallback"
fi

echo "== healthcheck flag agrees with the running server"
"${BIN}/aegisd" --healthcheck --port "${PORT}" > /dev/null || fail "healthcheck said unhealthy"
echo "   ok"

echo
echo "e2e-smoke: PASS"
