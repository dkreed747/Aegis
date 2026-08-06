import { expect, test } from '@playwright/test';

import { openConsole } from './helpers';

const HEADER_PX = 42;
const RAIL_PX = 290;
const MIN_ROOT_PX = 600;

const VIEWPORTS = [
  { width: 1024, height: 600 },
  { width: 1920, height: 1080 },
  { width: 3840, height: 2160 },
  { width: 900, height: 560 },
];

for (const viewport of VIEWPORTS) {
  test(`layout contract at ${String(viewport.width)}x${String(viewport.height)}`, async ({
    page,
  }) => {
    await page.setViewportSize(viewport);
    await openConsole(page);

    const header = await page.locator('header').boundingBox();
    expect(header).not.toBeNull();
    expect(header?.height).toBe(HEADER_PX);
    expect(header?.width).toBe(viewport.width);

    const scroll = await page.evaluate(() => ({
      docScrollWidth: document.documentElement.scrollWidth,
      docClientWidth: document.documentElement.clientWidth,
      bodyScrollHeight: document.body.scrollHeight,
    }));
    expect(scroll.docScrollWidth).toBeLessThanOrEqual(scroll.docClientWidth);

    const rail = await page.getByTestId('rail').boundingBox();
    expect(rail?.width).toBe(RAIL_PX);

    const main = await page.locator('main').boundingBox();
    const bottom = await page.getByTestId('bottom-bar').boundingBox();
    expect(main).not.toBeNull();
    expect(bottom).not.toBeNull();
    if (header === null || main === null || bottom === null) {
      return;
    }
    expect(main.width).toBe(viewport.width);
    expect(main.y).toBe(header.y + header.height);
    expect(bottom.y).toBeCloseTo(main.y + main.height, 1);

    if (viewport.height < MIN_ROOT_PX) {
      // Below the 600px root minimum the page scrolls vertically instead of clipping.
      expect(scroll.bodyScrollHeight).toBeGreaterThanOrEqual(MIN_ROOT_PX);
    } else {
      expect(bottom.y + bottom.height).toBeCloseTo(viewport.height, 1);
    }
  });
}
