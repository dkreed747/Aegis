import { expect, test } from '@playwright/test';

import { openConsole } from './helpers';

const CYCLES = 10;

declare global {
  interface Window {
    __ctxLost: number;
  }
}

test('expand/collapse x10 reuses one WebGL context and leaks nothing', async ({ page }) => {
  const pageErrors: string[] = [];
  page.on('pageerror', (error) => {
    pageErrors.push(error.message);
  });
  await page.addInitScript(() => {
    window.__ctxLost = 0;
    document.addEventListener(
      'webglcontextlost',
      () => {
        window.__ctxLost += 1;
      },
      true,
    );
  });

  await openConsole(page);
  await expect(page.locator('[data-testid="world-host-card"] canvas')).toBeVisible();

  const canvasCount = (): Promise<number> =>
    page.evaluate(() => document.querySelectorAll('canvas').length);
  const baseline = await canvasCount();

  for (let i = 0; i < CYCLES; i += 1) {
    await page.getByRole('button', { name: 'Expand 3D view' }).click();
    await expect(page.getByTestId('world-expanded')).toBeVisible();
    await expect(page.locator('[data-testid="world-host-expanded"] canvas')).toBeVisible();
    expect(await canvasCount()).toBeLessThanOrEqual(baseline);

    await page.getByRole('button', { name: 'Close', exact: true }).click();
    await expect(page.getByTestId('world-expanded')).toHaveCount(0);
    await expect(page.locator('[data-testid="world-host-card"] canvas')).toBeVisible();
    expect(await canvasCount()).toBeLessThanOrEqual(baseline);
  }

  expect(await canvasCount()).toBe(baseline);
  expect(await page.evaluate(() => window.__ctxLost)).toBe(0);
  expect(pageErrors).toEqual([]);
});
