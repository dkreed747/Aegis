import { expect, test } from '@playwright/test';

import { openConsole, toast } from './helpers';

const LIVE_SCRUB_TOAST = 'Switch to REPLAY to scrub the timeline';

function transportButton(page: import('@playwright/test').Page, name: string) {
  return page.getByTestId('bottom-bar').getByRole('button', { name, exact: true });
}

test('clicking the LIVE timeline shows the scrub hint toast', async ({ page }) => {
  await openConsole(page);

  // The LIVE timeline is aria-disabled (non-interactive for AT), so bypass
  // Playwright's actionability check — a real user can still click it.
  await page.getByRole('slider', { name: 'Timeline' }).click({ force: true });
  await expect(toast(page)).toHaveText(LIVE_SCRUB_TOAST);
});

test('REPLAY shows the empty state and disables the transport', async ({ page }) => {
  await openConsole(page);

  await page.getByRole('button', { name: 'REPLAY', exact: true }).click();
  await expect(page.getByText('No recordings available')).toBeVisible();

  await expect(transportButton(page, 'Skip back')).toBeDisabled();
  await expect(transportButton(page, 'Play')).toBeDisabled();
  await expect(transportButton(page, 'Skip forward')).toBeDisabled();

  // Scrubbing the empty replay timeline neither toasts nor moves a playhead.
  await page.getByRole('slider', { name: 'Timeline' }).click({ force: true });
  await expect(toast(page)).toHaveCount(0);
});
