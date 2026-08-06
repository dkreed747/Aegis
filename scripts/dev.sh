#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

if [[ "${1:-}" == "--mock" ]]; then
  echo "dev.sh --mock: not implemented yet (mock feed lands with the Playwright fixtures)" >&2
  exit 1
fi

export CYCLONEDDS_URI="file://$PWD/config/cyclonedds-loopback.xml"

trap 'kill 0' INT TERM EXIT

./build/backend/aegisd --config config/aegis.yml --port 8420 &
./build/backend/aegis-vehicle-sim --domain 0 --rate-hz 24 &

echo "waiting for aegisd /healthz ..."
until curl -sf http://localhost:8420/healthz >/dev/null 2>&1; do
  sleep 0.2
done
echo "aegisd is up"

cd frontend
npm run dev
