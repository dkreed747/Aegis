import { expect, test } from '@playwright/test';

import { openConsole, popover, popoverTrigger } from './helpers';

test('Escape closes the expanded 3D overlay first, popovers second', async ({ page }) => {
  await openConsole(page);

  await page.getByRole('button', { name: 'Expand 3D view' }).click();
  const world = page.getByTestId('world-expanded');
  await expect(world).toBeVisible();

  await popoverTrigger(page, 'health').click();
  await expect(popover(page, 'health')).toBeVisible();

  await page.keyboard.press('Escape');
  await expect(world).toHaveCount(0);
  await expect(popover(page, 'health')).toBeVisible();

  await page.keyboard.press('Escape');
  await expect(popover(page, 'health')).toHaveCount(0);
});
