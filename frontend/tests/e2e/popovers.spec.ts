import { expect, test } from '@playwright/test';

import { openConsole, popover, popoverTrigger } from './helpers';

test('opening a popover closes the one already open (mutual exclusion)', async ({ page }) => {
  await openConsole(page);

  await popoverTrigger(page, 'veh').click();
  await expect(popover(page, 'veh')).toBeVisible();

  await popoverTrigger(page, 'health').click();
  await expect(popover(page, 'veh')).toHaveCount(0);
  await expect(popover(page, 'health')).toBeVisible();

  await popoverTrigger(page, 'layers').click();
  await expect(popover(page, 'health')).toHaveCount(0);
  await expect(popover(page, 'layers')).toBeVisible();
});

test('outside click closes the open popover', async ({ page }) => {
  await openConsole(page);

  await popoverTrigger(page, 'health').click();
  await expect(popover(page, 'health')).toBeVisible();

  await page.mouse.click(400, 300);
  await expect(popover(page, 'health')).toHaveCount(0);
});

test('click inside a popover keeps it open ([data-pop] containment)', async ({ page }) => {
  await openConsole(page);

  await popoverTrigger(page, 'health').click();
  const pop = popover(page, 'health');
  await expect(pop).toBeVisible();

  await pop.getByText('DATA SOURCES').click();
  await page.waitForTimeout(150);
  await expect(pop).toBeVisible();

  await pop.getByText('GlobalPose', { exact: true }).click();
  await page.waitForTimeout(150);
  await expect(pop).toBeVisible();
});
