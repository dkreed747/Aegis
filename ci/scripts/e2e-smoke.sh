#!/usr/bin/env bash
#
# End-to-end smoke test, run INSIDE the built runtime image.
#
# Starts aegisd and the synthetic vehicle on a private DDS domain, then asserts
# the full path works: UMAA sample -> listener-driven reader -> decoder ->
# state store -> REST document -> SSE stream. This is the job that would have
# caught the listener deadlock, the drain livelock and the queue race, all of
# which produced a process that looked alive but served nothing.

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

echo "== starting aegisd on domain ${DOMAIN}, port ${PORT}"
"${BIN}/aegisd" --bind 127.0.0.1 --port "${PORT}" --domain "${DOMAIN}" \
  > "${WORK}/aegisd.log" 2>&1 &
AEGISD_PID=$!

echo "== starting synthetic vehicle"
"${BIN}/aegis-vehicle-sim" --domain "${DOMAIN}" --rate-hz 24 \
  > "${WORK}/sim.log" 2>&1 &
SIM_PID=$!

# Wait for the vehicle to appear rather than sleeping a fixed amount.
echo "== waiting for the vehicle to be discovered"
for _ in $(seq 1 60); do
  if curl -sf --max-time 2 "${BASE}/vehicles" 2>/dev/null | grep -q "${VEHICLE}"; then
    break
  fi
  sleep 0.5
done

if ! curl -sf --max-time 2 "${BASE}/vehicles" | grep -q "${VEHICLE}"; then
  echo "FAIL: vehicle never appeared" >&2
  echo "--- aegisd ---" >&2; cat "${WORK}/aegisd.log" >&2
  echo "--- sim ---"    >&2; cat "${WORK}/sim.log"    >&2
  exit 1
fi
echo "   ok: vehicle discovered"

echo "== health reports the topic LIVE with a matched writer"
curl -sf --max-time 5 "${BASE}/vehicles/${VEHICLE}/snapshot" > "${WORK}/snap.json"
python3 - "${WORK}/snap.json" <<'EOF'
import json, sys
doc = json.load(open(sys.argv[1]))
assert doc["v"] == 1, doc
pose = doc["pose"]
for key in ("lat", "lon", "hdgTrue", "depth", "alt", "ageMs"):
    assert key in pose, f"missing {key} in {pose}"
topics = doc["health"]["topics"]
pose_topic = next(t for t in topics if t["id"] == "GlobalPose")
assert pose_topic["liveness"] == "LIVE", pose_topic
assert pose_topic["writers"] >= 1, pose_topic
assert pose_topic["samples"] > 0, pose_topic
print(f"   ok: LIVE, writers={pose_topic['writers']}, samples={pose_topic['samples']}")
EOF

echo "== pose advances between snapshots"
FIRST=$(curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" | python3 -c 'import json,sys; print(json.load(sys.stdin)["pose"]["lat"])')
sleep 1
SECOND=$(curl -sf "${BASE}/vehicles/${VEHICLE}/snapshot" | python3 -c 'import json,sys; print(json.load(sys.stdin)["pose"]["lat"])')
if [[ "${FIRST}" == "${SECOND}" ]]; then
  echo "FAIL: pose did not change (${FIRST}); the pipeline is stalled" >&2
  exit 1
fi
echo "   ok: ${FIRST} -> ${SECOND}"

echo "== SSE stream delivers hello then ticks"
timeout 3 curl -sN "${BASE}/vehicles/${VEHICLE}/stream" > "${WORK}/sse.txt" || true
HELLO=$(grep -c '^event: hello' "${WORK}/sse.txt" || true)
TICKS=$(grep -c '^event: tick' "${WORK}/sse.txt" || true)
BEATS=$(grep -c '^: hb' "${WORK}/sse.txt" || true)
echo "   hello=${HELLO} ticks=${TICKS} heartbeats=${BEATS}"
[[ "${HELLO}" -eq 1 ]] || { echo "FAIL: expected exactly one hello frame" >&2; exit 1; }
[[ "${TICKS}" -ge 20 ]] || { echo "FAIL: expected >=20 ticks in 3s, got ${TICKS}" >&2; exit 1; }
# Heartbeats must NOT fire while data is flowing; if they do, the cadence
# regressed back to one comment per tick.
[[ "${BEATS}" -eq 0 ]] || { echo "FAIL: heartbeats fired while data flowed" >&2; exit 1; }

echo "== healthcheck flag agrees with the running server"
"${BIN}/aegisd" --healthcheck --port "${PORT}"

echo
echo "e2e-smoke: PASS"
