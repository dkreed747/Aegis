# Aegis Frontend

Vite + React + TypeScript console for Aegis 2.0 (view-only mission console).

## Quickstart

Run `aegisd` on `:8420` (the dev server proxies `/api` there, SSE-safe), then:

- `npm install`
- `npm run dev` — Vite dev server
- `npm run lint` — ESLint + Prettier check
- `npm run test:unit` — Vitest
- `npm run build` — typecheck, bundle to `dist/`, precompress `.gz` siblings

## Rules

- Offline-first: no external URLs anywhere (no CDNs, no webfonts, no remote tiles by default).
- Design tokens live in `src/theme/tokens.css` (exact table from `docs/design/README.md`); theme constants for future map/3D layers in `src/theme/themes.ts`.
- Icons are imported only via `src/components/common/Icon.tsx` (lint-enforced).
