import { expect } from '@playwright/test';
import type { Locator, Page } from '@playwright/test';

export const COORD_RE = /-?\d+\.\d{6}/;

export function telemetryValue(page: Page, label: string): Locator {
  return page.getByText(label, { exact: true }).locator('xpath=following-sibling::span[1]');
}

// Connected = a vehicle is selected and ticks are flowing (the latitude cell
// renders a 6-decimal coordinate instead of the em dash).
export async function openConsole(page: Page): Promise<void> {
  await page.goto('/');
  await expect(page.locator('header')).toBeVisible();
  await expect(telemetryValue(page, 'Latitude')).toHaveText(COORD_RE, { timeout: 20_000 });
}

export function popover(page: Page, id: 'veh' | 'health' | 'layers'): Locator {
  return page.locator(`div[data-pop="${id}"]`);
}

export function popoverTrigger(page: Page, id: 'veh' | 'health' | 'layers'): Locator {
  return page.locator(`button[data-pop="${id}"]`);
}

export function toast(page: Page): Locator {
  return page.getByRole('status');
}

export async function openModuleCard(page: Page, title: string): Promise<void> {
  const header = page.getByRole('button', { name: title });
  await header.click();
}

export interface SyntheticFile {
  name: string;
  type: string;
  bytes: number[];
}

// Real drag-drop needs OS file handles; a DataTransfer built in the page with
// File objects exercises the same React onDrop path.
export async function dropFilesOnMap(page: Page, files: SyntheticFile[]): Promise<void> {
  await page.evaluate((dropped) => {
    const dt = new DataTransfer();
    for (const f of dropped) {
      dt.items.add(new File([new Uint8Array(f.bytes)], f.name, { type: f.type }));
    }
    const host = document.querySelector('[data-testid="map-canvas-host"]');
    if (host === null) {
      throw new Error('map canvas host not found');
    }
    host.dispatchEvent(
      new DragEvent('drop', { bubbles: true, cancelable: true, dataTransfer: dt }),
    );
  }, files);
}
