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
grep -q '"liveness":"LIVE"' "${WORK}/snap.json" \
  || fail "GlobalPose is not LIVE: $(cat "${WORK}/snap.json")"

writers="$(jsonNumber "${WORK}/snap.json" writers)"
samples="$(jsonNumber "${WORK}/snap.json" samples)"
[ "${writers:-0}" -ge 1 ] || fail "expected >=1 matched writer, got '${writers}'"
[ "${samples:-0}" -gt 0 ] || fail "expected >0 samples, got '${samples}'"
echo "   ok: LIVE, writers=${writers}, samples=${samples}"

echo "== pose advances between snapshots"
curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/a.json" || fail "snapshot A failed"
sleep 1
curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/b.json" || fail "snapshot B failed"
first="$(jsonNumber "${WORK}/a.json" lat)"
second="$(jsonNumber "${WORK}/b.json" lat)"
[ -n "${first}" ] && [ -n "${second}" ] || fail "could not read latitude"
[ "${first}" != "${second}" ] || fail "pose did not change (${first}); the pipeline is stalled"
echo "   ok: ${first} -> ${second}"

echo "== SSE stream delivers hello then ticks"
timeout 3 curl -sN "${BASE}/vehicles/${VEHICLE}/stream" > "${WORK}/sse.txt" || true
hello="$(grep -c '^event: hello' "${WORK}/sse.txt" || true)"
ticks="$(grep -c '^event: tick' "${WORK}/sse.txt" || true)"
beats="$(grep -c '^: hb' "${WORK}/sse.txt" || true)"
echo "   hello=${hello} ticks=${ticks} heartbeats=${beats}"
[ "${hello}" -eq 1 ] || fail "expected exactly one hello frame, got ${hello}"
[ "${ticks}" -ge 20 ] || fail "expected >=20 ticks in 3s, got ${ticks}"
# Heartbeats must NOT fire while data is flowing; if they do, the cadence has
# regressed back to one keep-alive comment per tick.
[ "${beats}" -eq 0 ] || fail "heartbeats fired while data flowed"

echo "== healthcheck flag agrees with the running server"
"${BIN}/aegisd" --healthcheck --port "${PORT}" > /dev/null || fail "healthcheck said unhealthy"
echo "   ok"

echo
echo "e2e-smoke: PASS"
