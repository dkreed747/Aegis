import type { StateCreator } from 'zustand';

import type { StoreState } from '@/store';

export type OverlayType = 'tiff' | 'service';
export type OverlayBadge = 'LOCAL' | 'ONLINE';

export interface OverlayRow {
  id: string;
  type: OverlayType;
  name: string;
  source: string;
  badge: OverlayBadge;
  on: boolean;
  removable: boolean;
  url?: string;
  auth?: string;
}

export interface TiffOverlayInput {
  id: string;
  name: string;
  source: string;
}

export interface ServiceOverlayInput {
  name: string;
  url: string;
  auth: string;
}

export interface OverlaysSlice {
  overlays: OverlayRow[];
  toggleOverlay: (id: string) => void;
  addTiffOverlays: (rows: readonly TiffOverlayInput[]) => void;
  addServiceOverlay: (input: ServiceOverlayInput) => void;
  removeOverlay: (id: string) => void;
}

// Demo built-ins per the design spec: the tiff rows carry no file, so toggling
// them changes state only — no map source attaches until a real file is dropped.
export function seedOverlays(): OverlayRow[] {
  return [
    {
      id: 'survey',
      type: 'tiff',
      name: 'Site survey',
      source: 'site_survey_2026-07.tif · GeoTIFF · demo',
      badge: 'LOCAL',
      on: true,
      removable: false,
    },
    {
      id: 'bathy',
      type: 'tiff',
      name: 'Bathymetry',
      source: 'bathy_erie_2m.tif · GeoTIFF · demo',
      badge: 'LOCAL',
      on: false,
      removable: false,
    },
    {
      id: 'enc',
      type: 'service',
      name: 'Nautical chart',
      source: 'NOAA ENC · tile service',
      badge: 'ONLINE',
      on: false,
      removable: false,
    },
  ];
}

let nextOverlayNumber = 1;

export function newOverlayId(prefix: OverlayType): string {
  nextOverlayNumber += 1;
  return `${prefix}-${Date.now().toString(36)}-${String(nextOverlayNumber)}`;
}

// File-backed tiff rows are session-only (File handles do not survive reload);
// persisted rows are the built-ins (for on/off) plus custom tile services.
export function persistableOverlays(rows: readonly OverlayRow[]): OverlayRow[] {
  return rows.filter((row) => !row.removable || row.type === 'service');
}

function isOverlayRowLike(value: unknown): value is OverlayRow {
  if (typeof value !== 'object' || value === null) {
    return false;
  }
  const row = value as Record<string, unknown>;
  return typeof row.id === 'string' && typeof row.on === 'boolean';
}

export function mergePersistedOverlays(persisted: unknown): OverlayRow[] {
  const seeds = seedOverlays();
  if (!Array.isArray(persisted)) {
    return seeds;
  }
  const rows = persisted.filter(isOverlayRowLike);
  for (const seed of seeds) {
    const saved = rows.find((row) => row.id === seed.id);
    if (saved !== undefined) {
      seed.on = saved.on;
    }
  }
  const custom = rows.filter(
    (row) =>
      row.removable === true &&
      row.type === 'service' &&
      typeof row.name === 'string' &&
      typeof row.source === 'string',
  );
  return [...seeds, ...custom];
}

export const createOverlaysSlice: StateCreator<
  StoreState,
  [['zustand/persist', unknown]],
  [],
  OverlaysSlice
> = (set) => ({
  overlays: seedOverlays(),
  toggleOverlay: (id) =>
    set((state) => ({
      overlays: state.overlays.map((row) => (row.id === id ? { ...row, on: !row.on } : row)),
    })),
  addTiffOverlays: (rows) =>
    set((state) => ({
      overlays: [
        ...state.overlays,
        ...rows.map((row): OverlayRow => ({
          id: row.id,
          type: 'tiff',
          name: row.name,
          source: row.source,
          badge: 'LOCAL',
          on: true,
          removable: true,
        })),
      ],
    })),
  addServiceOverlay: (input) =>
    set((state) => ({
      overlays: [
        ...state.overlays,
        {
          id: newOverlayId('service'),
          type: 'service',
          name: input.name,
          source: `${input.url}${input.auth === '' ? '' : ' · auth ✓'}`,
          badge: 'ONLINE',
          on: true,
          removable: true,
          url: input.url,
          auth: input.auth,
        },
      ],
    })),
  removeOverlay: (id) =>
    set((state) => ({ overlays: state.overlays.filter((row) => row.id !== id) })),
});
