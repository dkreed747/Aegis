import { expect, test } from '@playwright/test';

import { openConsole, openModuleCard, telemetryValue } from './helpers';

// Runs against the real stack: `scripts/dev.sh` (aegisd + vehicle sim + vite),
// then `AEGIS_LIVE=1 npx playwright test live-slice`. AEGIS_BASE_URL overrides
// the default http://localhost:5173.
test.skip(process.env.AEGIS_LIVE === undefined, 'set AEGIS_LIVE=1 with scripts/dev.sh running');

const OBSERVE_MS = 2000;

test('@live telemetry advances over 2s', async ({ page }) => {
  await openConsole(page);

  const lat = telemetryValue(page, 'Latitude');
  const lon = telemetryValue(page, 'Longitude');
  const before = { lat: await lat.textContent(), lon: await lon.textContent() };
  await page.waitForTimeout(OBSERVE_MS);
  const after = { lat: await lat.textContent(), lon: await lon.textContent() };

  expect(after).not.toEqual(before);
});

test('@live zones list shows OpArea Alpha', async ({ page }) => {
  await openConsole(page);

  await openModuleCard(page, 'WATER ZONES');
  await expect(page.getByText('OpArea Alpha')).toBeVisible({ timeout: 15_000 });
});
