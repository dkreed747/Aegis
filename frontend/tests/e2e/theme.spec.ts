import { expect, test } from '@playwright/test';

import { openConsole } from './helpers';

async function themeAttr(page: import('@playwright/test').Page): Promise<string | undefined> {
  return page.evaluate(() => document.documentElement.dataset.theme);
}

test('theme toggle flips data-theme and persists across reload', async ({ page }) => {
  await openConsole(page);
  expect(await themeAttr(page)).toBe('dark');

  const toggle = page.getByRole('button', { name: 'Toggle theme' });
  await toggle.click();
  expect(await themeAttr(page)).toBe('light');

  await page.reload();
  await expect(page.locator('header')).toBeVisible();
  expect(await themeAttr(page)).toBe('light');

  await toggle.click();
  expect(await themeAttr(page)).toBe('dark');

  await page.reload();
  await expect(page.locator('header')).toBeVisible();
  expect(await themeAttr(page)).toBe('dark');
});
