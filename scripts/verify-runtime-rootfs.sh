#!/usr/bin/env bash
#
# Validates the ci/Dockerfile RUNTIME STAGE without a container runtime.
#
# This dev container has no CAP_SYS_ADMIN in its capability bounding set, so no
# namespace can be created and therefore no container runtime works -- docker,
# podman and buildah alike, with or without sudo. But CAP_SYS_CHROOT IS
# available, and skopeo pulls images over plain HTTP with no runtime at all.
# So the runtime stage can still be verified faithfully:
#
#   skopeo pull the real base -> extract layers -> populate exactly as the
#   Dockerfile COPYs -> chroot in -> run the binary.
#
# That covers what the CI verify:runtime job checks: the shared-library closure
# is complete against a genuinely minimal base (no gcc-toolset, no /opt/umaa),
# the config files landed, and aegisd actually executes.
#
# It does NOT replace building the image. The build stage, layer caching and
# Kaniko itself remain CI-only until the dev container gains CAP_SYS_ADMIN.
#
# Usage: sudo scripts/verify-runtime-rootfs.sh [work-dir]

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="${1:-/tmp/aegis-rootfs}"
BASE_IMAGE="${AEGIS_RUNTIME_IMAGE:-registry.access.redhat.com/ubi10/ubi-minimal:latest}"
ROOTFS="${WORK}/rootfs"
LAYERS="${WORK}/layers"

if [[ "$(id -u)" -ne 0 ]]; then
  echo "must run as root (chroot needs CAP_SYS_CHROOT): sudo $0" >&2
  exit 1
fi

echo "== staging the install prefix"
sudo -u "#${SUDO_UID:-1000}" env HOME="${HOME}" "${ROOT}/scripts/stage-runtime.sh" amd64-release \
  > "${WORK}.stage.log" 2>&1 || { tail -20 "${WORK}.stage.log"; exit 1; }

echo "== fetching ${BASE_IMAGE}"
rm -rf "${WORK}"
mkdir -p "${LAYERS}" "${ROOTFS}"
skopeo --insecure-policy copy "docker://${BASE_IMAGE}" "dir:${LAYERS}" > /dev/null

echo "== unpacking base layers"
# Layer order matters; manifest.json lists them bottom-up.
python3 - "${LAYERS}" <<'PYEOF' | while read -r blob; do tar -xf "${LAYERS}/${blob}" -C "${ROOTFS}"; done
import json, sys, os
manifest = json.load(open(os.path.join(sys.argv[1], "manifest.json")))
for layer in manifest["layers"]:
    print(layer["digest"].split(":", 1)[1])
PYEOF

echo "== populating exactly as ci/Dockerfile COPYs"
cp -a "${ROOT}/stage/opt/aegis" "${ROOTFS}/opt/aegis"
mkdir -p "${ROOTFS}/etc/aegis"
cp "${ROOT}/config/aegis.yml" \
   "${ROOT}/config/log4cxx.xml" \
   "${ROOT}/config/cyclonedds-container.xml" \
   "${ROOT}/config/cyclonedds-loopback.xml" \
   "${ROOTFS}/etc/aegis/"
cp "${ROOT}/ci/scripts/e2e-smoke.sh" "${ROOTFS}/opt/aegis/bin/e2e-smoke.sh"

# Mirrors the Dockerfile's ld.so.conf.d step. Without it, transitive
# dependencies of third-party libraries (liblog4cxx -> libaprutil-1, libldap)
# are unresolvable: DT_RUNPATH is not inherited by transitive deps.
echo /opt/aegis/lib64 > "${ROOTFS}/etc/ld.so.conf.d/aegis.conf"
chroot "${ROOTFS}" ldconfig

echo
echo "== [1/5] aegisd runs against a minimal base"
chroot "${ROOTFS}" env -i PATH=/usr/bin:/bin /opt/aegis/bin/aegisd --version

echo "== [2/5] no unresolved shared objects"
for binary in aegisd aegis-vehicle-sim; do
  if chroot "${ROOTFS}" env -i PATH=/usr/bin:/bin ldd "/opt/aegis/bin/${binary}" \
       | grep "not found"; then
    echo "FAIL: ${binary} has unresolved dependencies" >&2
    exit 1
  fi
  echo "   ok: ${binary}"
done

echo "== [3/5] config files present"
for f in aegis.yml cyclonedds-container.xml log4cxx.xml; do
  test -f "${ROOTFS}/etc/aegis/${f}" || { echo "FAIL: missing ${f}" >&2; exit 1; }
  echo "   ok: /etc/aegis/${f}"
done

echo "== [4/5] web root matches the image's AEGIS_WEB_ROOT"
# The single-container image serves the console itself; ci/Dockerfile.console is
# deliberately out of scope here, since this script validates a shared-library
# closure and nginx has none. verify:console owns that image.
WEB_ROOT="${ROOTFS}/opt/aegis/share/aegis/web"
if [ -d "${WEB_ROOT}" ]; then
  test -f "${WEB_ROOT}/index.html" \
    || { echo "FAIL: web root has no index.html" >&2; exit 1; }
  echo "   ok: /opt/aegis/share/aegis/web/index.html"
  echo "   note: $(find "${WEB_ROOT}" -name '*.gz' | wc -l) precompressed siblings"
else
  echo "   skipped: staged without a web root (see scripts/stage-runtime.sh)"
fi

echo "== [5/5] image size"
echo "   base:   $(du -sh "${ROOTFS}" --exclude=opt/aegis | cut -f1)"
echo "   aegis:  $(du -sh "${ROOTFS}/opt/aegis" | cut -f1)"
echo "   total:  $(du -sh "${ROOTFS}" | cut -f1)"

echo
echo "verify-runtime-rootfs: PASS"
