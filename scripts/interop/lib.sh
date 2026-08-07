# Shared helpers for the interop harness. Sourced, not executed.
#
# The assertion style is lifted from ci/scripts/e2e-smoke.sh deliberately: pure
# curl/grep/sed, no jq and no python, so the same idioms read the same in both
# places.
#
# TODO(aegis-#15): e2e-smoke.sh cannot source this -- it is installed standalone
# into the runtime image, where scripts/ does not exist. De-duplicating needs
# that constraint solved first.

AEGIS_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PASS_COUNT=0
FAIL_COUNT=0
PIDS=()

fail() {
  echo "  FAIL: $*" >&2
  FAIL_COUNT=$((FAIL_COUNT + 1))
}

pass() {
  echo "  ok: $*"
  PASS_COUNT=$((PASS_COUNT + 1))
}

check() {
  # check <description> <condition-exit-status-already-evaluated>
  if [ "$2" -eq 0 ]; then
    pass "$1"
  else
    fail "$1"
  fi
}

section() {
  echo
  echo "== $*"
}

# Extract a JSON number by key from a blob. First match wins.
jsonNumber() {
  sed -n "s/.*\"$2\":\([-0-9.eE+]*\).*/\1/p" <<< "$1" | head -1
}

# Extract a JSON string by key from a blob. First match wins.
jsonString() {
  sed -n "s/.*\"$2\":\"\([^\"]*\)\".*/\1/p" <<< "$1" | head -1
}

countOf() {
  # countOf <haystack> <needle>
  grep -o "$2" <<< "$1" | wc -l | tr -d ' '
}

waitForUrl() {
  # waitForUrl <url> <attempts>
  local url="$1" attempts="${2:-60}" i
  for i in $(seq 1 "${attempts}"); do
    if curl -sf "${url}" >/dev/null 2>&1; then
      return 0
    fi
    sleep 0.5
  done
  return 1
}

# Each child gets its own process group so teardown can take out the whole tree.
# NOT `kill 0` like scripts/dev.sh -- that targets the caller's group and would
# kill an interactive shell.
startBg() {
  setsid "$@" &
  PIDS+=("$!")
  echo "$!"
}

cleanup() {
  local pid still i
  for pid in "${PIDS[@]:-}"; do
    [ -n "${pid}" ] && kill -TERM "-${pid}" 2>/dev/null || true
  done
  # UMAA dispose-on-destruct is itself under test in the dropout phase, so give
  # graceful shutdown real time before escalating.
  for i in $(seq 1 20); do
    still=0
    for pid in "${PIDS[@]:-}"; do
      [ -n "${pid}" ] && kill -0 "${pid}" 2>/dev/null && still=1
    done
    [ "${still}" -eq 0 ] && break
    sleep 0.25
  done
  for pid in "${PIDS[@]:-}"; do
    [ -n "${pid}" ] && kill -KILL "-${pid}" 2>/dev/null || true
  done
}

# Refuse to start on top of a previous run. Autopilot's README warns that two
# instances sharing identity.* on one domain fail in confusing ways.
preflight() {
  local port="$1" consolePort="${2:-}"
  if curl -sf "http://127.0.0.1:${port}/healthz" >/dev/null 2>&1; then
    echo "preflight: something already answers on ${port}; refusing to start" >&2
    exit 1
  fi
  if [ -n "${consolePort}" ] && curl -sf "http://127.0.0.1:${consolePort}/api/state" >/dev/null 2>&1; then
    echo "preflight: something already answers on ${consolePort}; refusing to start" >&2
    exit 1
  fi
}

summary() {
  echo
  echo "================================"
  echo "  passed: ${PASS_COUNT}   failed: ${FAIL_COUNT}"
  echo "================================"
  [ "${FAIL_COUNT}" -eq 0 ] || return 1
  return 0
}
