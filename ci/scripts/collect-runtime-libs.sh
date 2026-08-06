#!/usr/bin/env bash
#
# Copies the shared-library closure of a binary into a destination directory,
# skipping the glibc/loader set that every base image already provides.
#
# This is what makes /opt/aegis a self-contained relocatable prefix. aegisd
# links CycloneDDS, the UMAA types, umaa-cpp, log4cxx, yaml-cpp, fmt,
# GeographicLib and -- easy to forget -- gcc-toolset-15's libstdc++.so.6, none
# of which exist in a minimal runtime image. Walking ldd to a fixpoint keeps
# this correct as dependencies change instead of hard-coding a list.
#
# Known limitation: ldd does not see dlopen()ed libraries. Aegis has none
# (CycloneDDS security plugins are not enabled).
#
# Usage: collect-runtime-libs.sh <binary> <dest-dir>

set -euo pipefail

BINARY="${1:?usage: collect-runtime-libs.sh <binary> <dest-dir>}"
DEST="${2:?usage: collect-runtime-libs.sh <binary> <dest-dir>}"

mkdir -p "${DEST}"
DEST_REAL="$(readlink -f "${DEST}")"

# Provided by the base image; copying them invites ABI conflicts.
SKIP_RE='^(libc|libm|libpthread|librt|libdl|libutil|libresolv|ld-linux.*|linux-vdso)\.'

copied=0
while read -r name path; do
  [[ -z "${path}" || ! -e "${path}" ]] && continue
  [[ "${name}" =~ ${SKIP_RE} ]] && continue
  # Follow the symlink chain so the real object AND its soname link land in
  # the prefix; the dynamic loader resolves by soname, not by real name.
  real="$(readlink -f "${path}")"
  # Aegis's own libraries are already installed into the prefix; copying them
  # onto themselves is an error, not a no-op.
  [[ "$(dirname "${real}")" == "${DEST_REAL}" ]] && continue
  cp -u "${real}" "${DEST}/"
  base="$(basename "${real}")"
  if [[ "${name}" != "${base}" ]]; then
    ln -sf "${base}" "${DEST}/${name}"
  fi
  copied=$((copied + 1))
done < <(ldd "${BINARY}" | awk '/=>/ && $3 ~ /^\// {print $1, $3}')

echo "collect-runtime-libs: copied ${copied} libraries into ${DEST}"

# Fail loudly here rather than at container start.
if ldd "${BINARY}" | grep -q "not found"; then
  echo "collect-runtime-libs: unresolved dependencies remain:" >&2
  ldd "${BINARY}" | grep "not found" >&2
  exit 1
fi
