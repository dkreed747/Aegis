import process from 'node:process';

import { defineConfig, devices } from '@playwright/test';

// AEGIS_LIVE runs the @live slice against an already-running scripts/dev.sh
// stack (aegisd + sim + vite); the default runs everything against the
// recorded-fixture mock feed.
const live = process.env.AEGIS_LIVE !== undefined;
const baseURL = live
  ? (process.env.AEGIS_BASE_URL ?? 'http://localhost:5173')
  : 'http://localhost:5199';

export default defineConfig({
  testDir: './tests/e2e',
  timeout: 45_000,
  retries: 1,
  projects: [{ name: 'chromium', use: { ...devices['Desktop Chrome'] } }],
  use: {
    baseURL,
    trace: 'on-first-retry',
  },
  ...(live
    ? {}
    : {
        webServer: [
          {
            command: 'node tests/mock-feed/server.mjs --port 8420',
            url: 'http://localhost:8420/healthz',
            reuseExistingServer: false,
            timeout: 15_000,
          },
          {
            command: 'npx vite --port 5199 --strictPort',
            url: 'http://localhost:5199/',
            reuseExistingServer: false,
            timeout: 30_000,
          },
        ],
      }),
});
