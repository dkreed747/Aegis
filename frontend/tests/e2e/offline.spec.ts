import { expect, test } from '@playwright/test';

import { openConsole, openModuleCard, popoverTrigger } from './helpers';

const LOCAL_HOSTS = new Set(['localhost', '127.0.0.1', '[::1]']);
const SETTLE_MS = 3000;

// THE offline guarantee: with every non-localhost request aborted, the whole
// console works and never even attempts to leave the machine.
test('exercising the full UI attempts zero non-localhost requests', async ({ page }) => {
  const attempted: string[] = [];
  await page.route('**/*', async (route) => {
    const { hostname } = new URL(route.request().url());
    if (LOCAL_HOSTS.has(hostname)) {
      await route.continue();
    } else {
      attempted.push(route.request().url());
      await route.abort();
    }
  });

  await openConsole(page);

  for (const pop of ['veh', 'health', 'layers'] as const) {
    await popoverTrigger(page, pop).click();
    await expect(page.locator(`div[data-pop="${pop}"]`)).toBeVisible();
  }
  await page.getByRole('button', { name: 'Add tile service' }).click();
  await expect(page.getByLabel('Tile URL template')).toBeVisible();
  await page.keyboard.press('Escape');

  for (const title of ['WATER ZONES', 'PAYLOADS']) {
    await openModuleCard(page, title);
  }
  // The recorded wire carries both zones, so this asserts the mission-feature
  // render path runs with zero network -- stronger than an empty state would be.
  await expect(page.getByText('OpArea Alpha')).toBeVisible();
  await expect(page.getByText('No-Go Bravo')).toBeVisible();

  await page.getByRole('button', { name: 'Channels' }).click();
  await expect(page.getByRole('button', { name: 'Speed over ground' })).toBeVisible();

  await page.getByRole('button', { name: 'Expand 3D view' }).click();
  await expect(page.getByTestId('world-expanded')).toBeVisible();
  await page.keyboard.press('Escape');

  await page.waitForTimeout(SETTLE_MS);
  expect(attempted).toEqual([]);
});
