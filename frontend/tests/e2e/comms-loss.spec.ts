import { expect, test } from '@playwright/test';

import { COORD_RE, openConsole, popoverTrigger, telemetryValue } from './helpers';

// The mock feed's control hook is not part of the real backend.
test.skip(process.env.AEGIS_LIVE !== undefined, 'drives the mock feed control hook');

const MOCK_FEED = 'http://localhost:8420';
// hello.heartbeatMs is 10000 and tickHz 20, so the console declares the link
// down 3 s (watchdog) + 20 s (link timeout) after the last frame.
const DECLARE_MS = 30_000;

test.describe('comms dropout', () => {
  test.afterEach(async ({ request }) => {
    await request.get(`${MOCK_FEED}/__control/unmute`);
  });

  test('a silently quiet stream becomes NO COMMS, not CONNECTING forever', async ({
    page,
    request,
  }) => {
    test.setTimeout(90_000);

    // GIVEN: a live console with telemetry flowing
    await openConsole(page);
    const latitude = telemetryValue(page, 'Latitude');
    await expect(latitude).toHaveText(COORD_RE);

    // WHEN: the feed goes quiet without closing the stream -- an out-of-range
    // robot, not a server error
    await request.get(`${MOCK_FEED}/__control/mute`);

    // THEN: the console names the condition rather than claiming to be connecting
    await expect(page.getByTestId('comms-banner')).toBeVisible({ timeout: DECLARE_MS });
    await expect(page.getByTestId('live-chip-offline')).toBeVisible();
    await expect(page.getByText('NO COMMS').first()).toBeVisible();
    expect(await page.getByText('CONNECTING…').count()).toBe(0);

    // THEN: the last known fix is still readable and frozen, not blanked, and
    // the view is marked stale so it cannot be mistaken for a live one
    await expect(latitude).toHaveText(COORD_RE);
    const frozen = await latitude.textContent();
    await page.waitForTimeout(2000);
    await expect(latitude).toHaveText(frozen ?? '');
    await expect(page.locator('main[data-stale="true"]')).toBeVisible();
    await expect(page.getByText(/last contact \d\d:\d\d ago/)).toBeVisible();
  });

  test('the data-sources badge stops reporting counts while offline', async ({ page, request }) => {
    test.setTimeout(90_000);

    // GIVEN: a live console whose badge is reporting real counts
    await openConsole(page);
    const badge = popoverTrigger(page, 'health');
    await expect(badge).not.toContainText('—');

    // WHEN: the feed goes quiet
    await request.get(`${MOCK_FEED}/__control/mute`);
    await expect(page.getByTestId('comms-banner')).toBeVisible({ timeout: DECLARE_MS });

    // THEN: it goes to em dashes rather than freezing on the last good ratio,
    // which would read as a healthy vehicle for the whole outage
    await expect(badge).toContainText('— / — sources');
  });

  test('recovers to LIVE when the feed comes back', async ({ page, request }) => {
    test.setTimeout(90_000);

    // GIVEN: a console that has declared the link down
    await openConsole(page);
    await request.get(`${MOCK_FEED}/__control/mute`);
    await expect(page.getByTestId('comms-banner')).toBeVisible({ timeout: DECLARE_MS });

    // WHEN: the feed resumes
    await request.get(`${MOCK_FEED}/__control/unmute`);

    // THEN: the banner clears and telemetry advances again
    await expect(page.getByTestId('comms-banner')).toBeHidden({ timeout: 15_000 });
    await expect(page.getByText('LIVE').first()).toBeVisible();
    await expect(page.locator('main[data-stale="true"]')).toHaveCount(0);
  });
});
