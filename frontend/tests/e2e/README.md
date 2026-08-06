# Aegis frontend end-to-end tests

Playwright specs that drive the built console in headless chromium against
`tests/mock-feed/server.mjs`, a dependency-free node server replaying the
recorded contract fixtures (`tests/mock-feed/fixtures/`) over the real
`/api/v1` paths — no DDS or backend build required.

## Running locally

```sh
cd frontend
npm ci
npx playwright install chromium --with-deps
npm run test:e2e          # mock feed + vite are started/stopped automatically
```

On minimal RHEL dev containers without root, chromium's system libraries can
be provided user-locally instead of `--with-deps`:

```sh
dnf download --resolve --destdir /tmp/rpms \
  nspr nss nss-util atk at-spi2-atk at-spi2-core libX11 libXcomposite \
  libXdamage libXext libXfixes libXrandr mesa-libgbm libxcb libxkbcommon alsa-lib
mkdir -p /tmp/chromium-libs && cd /tmp/chromium-libs
for rpm in /tmp/rpms/*.rpm; do rpm2archive - < "$rpm" | tar xz; done
LD_LIBRARY_PATH=/tmp/chromium-libs/usr/lib64 npm run test:e2e
```

The live vertical slice is skipped unless `AEGIS_LIVE` is set. To run it,
start the real stack first, then point Playwright at it:

```sh
./scripts/dev.sh          # aegisd + vehicle sim + vite (terminal 1)
cd frontend && AEGIS_LIVE=1 npx playwright test live-slice   # terminal 2
```

`AEGIS_BASE_URL` overrides the default `http://localhost:5173` when the dev
server runs elsewhere. With `AEGIS_LIVE` set, Playwright starts no servers of
its own.

## In CI

The suite runs as `test:web-e2e` in `.gitlab-ci.yml`.

Notes:

- The Playwright image tag must match the `@playwright/test` version in
  `frontend/package.json`; bump both together (or swap to `node:22` +
  `npx playwright install chromium --with-deps`).
- `test-results/` holds traces from retried failures (`trace: on-first-retry`);
  view with `npx playwright show-trace <zip>`.
- The mock feed and the vite dev server are launched by `playwright.config.ts`
  (`webServer`, ports 8420/5199) — the job needs no services.

## Fixture replay fidelity

- `stream.sse` frames are replayed in recorded order, looped forever, one tick
  per 50 ms (~20 Hz) with `t`/`seq` rewritten so time always advances; `state`
  events keep their recorded position and get a monotonically increasing
  `stateSeq`; `health` is re-emitted every 20 ticks (~1 Hz).
- `/snapshot` reports the server's current `seq`/`stateSeq` so the
  snapshot-then-state-event ordering contract holds across reconnects.
- `/channels/history` timestamps are shifted so `toMs` = now.
- The recording was re-taken from the feature-complete wire, so it carries all
  four mission features (the "OpArea Alpha" keep-in and "No-Go Bravo" keep-out
  zones, the ordered "Survey Route Alpha" route, and the "Loiter Charlie"
  circle) plus an EXECUTING objective and the SAS payload. Specs assert against
  the populated path; empty states are covered by unit tests, which can
  construct them directly.
