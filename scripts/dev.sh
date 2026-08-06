#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

MOCK=0
if [[ "${1:-}" == "--mock" ]]; then
  MOCK=1
fi

trap 'kill 0' INT TERM EXIT

if [[ "${MOCK}" -eq 1 ]]; then
  # No build and no DDS: the recorded-wire mock feed serves the same /api/v1
  # surface the Playwright suite rides on. Frontend work needs nothing else.
  node frontend/tests/mock-feed/server.mjs --port 8420 &
else
  export CYCLONEDDS_URI="file://$PWD/config/cyclonedds-loopback.xml"
  ./build/backend/aegisd --config config/aegis.yml --port 8420 &
  ./build/backend/aegis-vehicle-sim --domain 0 --rate-hz 24 &
fi

FEED=$([[ "${MOCK}" -eq 1 ]] && echo "mock feed" || echo "aegisd")

echo "waiting for ${FEED} /healthz ..."
until curl -sf http://localhost:8420/healthz >/dev/null 2>&1; do
  sleep 0.2
done
echo "${FEED} is up"

cd frontend
npm run dev
