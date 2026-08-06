# syntax=docker/dockerfile:1
#
# Aegis mission console: the aegisd daemon plus the built web console, in one
# image serving one port.
#
#   frontend-build node:22-slim     -> /src/frontend/dist (with .gz siblings)
#   backend-build  umaa-cyclone-cpp -> /opt/aegis (installs dist as web root)
#   runtime        ubi10-minimal    -> /opt/aegis + its .so closure, non-root
#
# Docker is NOT available in the dev container, so this file is never built
# locally. CI builds it with Kaniko. Two consequences shape it:
#   - it stays deliberately boring: no BuildKit-only features beyond the syntax
#     line, no RUN --mount=type=cache (Kaniko does not support cache mounts);
#   - scripts/stage-runtime.sh reproduces the runtime PREFIX locally so the
#     shared-library closure can be validated without Docker.

# Includes the registry port: the GitLab container registry listens on :5050,
# and CI passes the same value via --build-arg. `docker compose build` uses
# this default, so it has to be correct on its own.
ARG BASE_IMAGE=gitlab.bongo-barley.ts.net:5050/poseidon/utility/development-containers/umaa-cyclone-cpp:latest
ARG RUNTIME_IMAGE=registry.access.redhat.com/ubi10/ubi-minimal:latest

# ============================================================================
# Stage 1: frontend
# ============================================================================
FROM node:22-slim AS frontend-build
WORKDIR /src/frontend

# Lockfile first so source edits do not re-run npm ci.
COPY frontend/package.json frontend/package-lock.json ./
RUN npm ci
COPY frontend/ ./
RUN npm run build

# ============================================================================
# Stage 2: backend
# ============================================================================
FROM ${BASE_IMAGE} AS backend-build
USER root
WORKDIR /src/aegis

# Narrow COPY set, ordered least-to-most volatile: editing docs or CI must not
# invalidate the expensive UMAA template compile.
COPY CMakeLists.txt CMakePresets.json ./
COPY cmake/        cmake/
COPY third-party/  third-party/
COPY umaa-cpp/     umaa-cpp/
COPY config/       config/
COPY backend/      backend/
COPY ci/scripts/   ci/scripts/
COPY --from=frontend-build /src/frontend/dist /src/frontend/dist

RUN cmake --preset amd64-release \
        -DCMAKE_INSTALL_PREFIX=/opt/aegis \
        -DAEGIS_BUILD_TESTS=OFF \
        -DAEGIS_BUILD_DDS_TESTS=OFF \
        -DAEGIS_WEB_DIST=/src/frontend/dist \
    && cmake --build --preset amd64-release \
    && cmake --install build \
    && ci/scripts/collect-runtime-libs.sh /opt/aegis/bin/aegisd /opt/aegis/lib64 \
    && ci/scripts/collect-runtime-libs.sh /opt/aegis/bin/aegis-vehicle-sim /opt/aegis/lib64 \
    && rm -rf build

# ============================================================================
# Stage 2: lean runtime
# ============================================================================
FROM ${RUNTIME_IMAGE} AS runtime
ARG AEGIS_UID=10001

RUN microdnf install -y --nodocs shadow-utils libuuid \
    && groupadd -g ${AEGIS_UID} aegis \
    && useradd -u ${AEGIS_UID} -g ${AEGIS_UID} -M -d /opt/aegis -s /sbin/nologin aegis \
    && microdnf remove -y shadow-utils \
    && microdnf clean all \
    && mkdir -p /etc/aegis

COPY --from=backend-build /opt/aegis /opt/aegis
COPY config/aegis.yml config/log4cxx.xml /etc/aegis/
COPY config/cyclonedds-container.xml config/cyclonedds-loopback.xml /etc/aegis/
# The CI e2e smoke test runs inside this image and needs the loopback profile.
COPY ci/scripts/e2e-smoke.sh /opt/aegis/bin/e2e-smoke.sh

# Register the prefix with the dynamic loader.
#
# The binaries' own RUNPATH ($ORIGIN/../lib64) is NOT enough. DT_RUNPATH, unlike
# the older DT_RPATH, is not inherited by transitive dependencies: when the
# loader resolves liblog4cxx's own NEEDED entries (libaprutil-1, libldap,
# liblber) it consults liblog4cxx's RUNPATH, which points at build-machine
# paths that do not exist here. Those libraries ARE collected into
# /opt/aegis/lib64; this is what makes them findable.
RUN echo /opt/aegis/lib64 > /etc/ld.so.conf.d/aegis.conf && ldconfig

# umaa-cpp's logger resolves "log4cxx.xml" relative to the WORKING DIRECTORY,
# not via LOG4CXX_CONFIGURATION, so the working directory has to be the one
# holding it or every logger prints a "could not read configuration" banner.
WORKDIR /etc/aegis

ENV PATH=/opt/aegis/bin:${PATH} \
    AEGIS_CONFIG=/etc/aegis/aegis.yml \
    AEGIS_WEB_ROOT=/opt/aegis/share/aegis/web \
    CYCLONEDDS_URI=file:///etc/aegis/cyclonedds-container.xml

EXPOSE 8420
USER ${AEGIS_UID}

# Uses the binary itself, so the runtime image needs no curl.
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD ["/opt/aegis/bin/aegisd", "--healthcheck", "--port", "8420"]

ENTRYPOINT ["/opt/aegis/bin/aegisd"]
# Overrides the binary's 127.0.0.1 default. Exposing the console is therefore
# one readable line rather than a hidden default.
CMD ["--bind", "0.0.0.0", "--port", "8420", "--domain", "0"]
