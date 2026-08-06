#!/usr/bin/env bash
#
# Reproduces the container's runtime PREFIX locally, without Docker.
#
# Docker is not available inside the dev container, so ci/Dockerfile can only
# be built in CI. This script gets ~80% of the feedback in seconds: it installs
# to a staging prefix, runs the same collect-runtime-libs.sh the Dockerfile
# uses, then executes the binary with a SCRUBBED environment. That last part is
# the point -- it catches the "it only worked because /opt was on the path"
# class of failure, which is most missing-.so bugs.
#
# Usage: scripts/stage-runtime.sh [preset]

set -euo pipefail

PRESET="${1:-amd64-release}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
STAGE="${ROOT}/stage"

cd "${ROOT}"
rm -rf "${STAGE}"

cmake --preset "${PRESET}" \
  -DCMAKE_INSTALL_PREFIX="${STAGE}/opt/aegis" \
  -DAEGIS_BUILD_TESTS=OFF \
  -DAEGIS_BUILD_DDS_TESTS=OFF
cmake --build --preset "${PRESET}"
cmake --install build

LIBDIR="${STAGE}/opt/aegis/lib64"
[[ -d "${LIBDIR}" ]] || LIBDIR="${STAGE}/opt/aegis/lib"
ci/scripts/collect-runtime-libs.sh "${STAGE}/opt/aegis/bin/aegisd" "${LIBDIR}"

echo
echo "=== running with a scrubbed environment ==="
env -i PATH=/usr/bin:/bin "${STAGE}/opt/aegis/bin/aegisd" --version

echo
echo "staged prefix: ${STAGE}/opt/aegis"
echo "size: $(du -sh "${STAGE}/opt/aegis" | cut -f1)"
