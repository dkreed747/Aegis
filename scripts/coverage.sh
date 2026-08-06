#!/usr/bin/env bash
#
# Produces a Cobertura report from a coverage-instrumented build.
#
# Neither lcov nor gcovr is installed in the dev image, so this prefers gcovr
# if a developer has pip-installed it and otherwise falls back to gcc 15's
# `gcov --json-format` piped through a small stdlib-only converter we own. The
# clean long-term fix is gcovr in the umaa-cyclone-cpp image.
#
# Usage: scripts/coverage.sh [build-dir] [out-dir]

set -euo pipefail

BUILD="${1:-build}"
OUT="${2:-coverage}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

mkdir -p "${OUT}"

if command -v gcovr > /dev/null 2>&1; then
  gcovr --root "${ROOT}" \
        --filter "${ROOT}/backend/src" \
        --filter "${ROOT}/backend/include" \
        --exclude ".*third-party.*" \
        --exclude ".*umaa-cpp.*" \
        --xml "${OUT}/cobertura.xml" \
        --print-summary
  exit 0
fi

echo "gcovr not found; using gcov --json-format fallback" >&2
python3 "${ROOT}/scripts/gcov_to_cobertura.py" \
  --build "${BUILD}" \
  --root "${ROOT}" \
  --output "${OUT}/cobertura.xml"
