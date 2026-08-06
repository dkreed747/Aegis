import { expect, test } from '@playwright/test';

import { dropFilesOnMap, openConsole, popover, toast } from './helpers';

const REJECTION_TOAST = 'Only .tif / .geotiff files can be overlaid';
const PNG_BYTES = [0x89, 0x50, 0x4e, 0x47];
const NOT_A_TIFF_BYTES = [0x00, 0x01, 0x02, 0x03];

test('dropping a .png shows the rejection toast and adds nothing', async ({ page }) => {
  await openConsole(page);

  await dropFilesOnMap(page, [{ name: 'chart.png', type: 'image/png', bytes: PNG_BYTES }]);

  await expect(toast(page)).toHaveText(REJECTION_TOAST);
  await expect(popover(page, 'layers')).toHaveCount(0);
});

test('dropping a .tif adds an overlay row and opens the overlays popover', async ({ page }) => {
  await openConsole(page);

  await dropFilesOnMap(page, [{ name: 'erie.tif', type: 'image/tiff', bytes: NOT_A_TIFF_BYTES }]);

  await expect(toast(page)).toHaveText('Added 1 overlay');
  const pop = popover(page, 'layers');
  await expect(pop).toBeVisible();
  await expect(pop.getByText('erie', { exact: true })).toBeVisible();
  await expect(pop.getByText('erie.tif · GeoTIFF · dropped')).toBeVisible();
});
