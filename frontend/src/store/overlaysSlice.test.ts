import { useStore } from '@/store';
import { mergePersistedOverlays, persistableOverlays, seedOverlays } from '@/store/overlaysSlice';
import type { OverlayRow } from '@/store/overlaysSlice';

const CUSTOM_SERVICE: OverlayRow = {
  id: 'service-persisted-1',
  type: 'service',
  name: 'tiles.example.com',
  source: 'https://tiles.example.com/{z}/{x}/{y}.png · auth ✓',
  badge: 'ONLINE',
  on: true,
  removable: true,
  url: 'https://tiles.example.com/{z}/{x}/{y}.png',
  auth: 'key=abc',
};

describe('overlaysSlice', () => {
  beforeEach(() => {
    useStore.setState({ overlays: seedOverlays() });
  });

  it('seeds the three built-in demo rows per the design spec', () => {
    // GIVEN: a freshly seeded store
    // WHEN: reading the overlay rows
    const rows = useStore.getState().overlays;

    // THEN: Site survey (on), Bathymetry (off) and Nautical chart (off) exist
    expect(rows.map((row) => row.id)).toEqual(['survey', 'bathy', 'enc']);
    const [survey, bathy, enc] = rows as [OverlayRow, OverlayRow, OverlayRow];
    expect(survey).toMatchObject({
      type: 'tiff',
      name: 'Site survey',
      source: 'site_survey_2026-07.tif · GeoTIFF · demo',
      badge: 'LOCAL',
      on: true,
      removable: false,
    });
    expect(bathy).toMatchObject({
      type: 'tiff',
      source: 'bathy_erie_2m.tif · GeoTIFF · demo',
      badge: 'LOCAL',
      on: false,
    });
    expect(enc).toMatchObject({
      type: 'service',
      name: 'Nautical chart',
      source: 'NOAA ENC · tile service',
      badge: 'ONLINE',
      on: false,
      removable: false,
    });
    expect(enc.url).toBeUndefined();
  });

  it('toggles a row on and off by id', () => {
    // GIVEN: the seeded rows
    // WHEN: toggling Bathymetry twice
    useStore.getState().toggleOverlay('bathy');
    expect(useStore.getState().overlays.find((row) => row.id === 'bathy')?.on).toBe(true);
    useStore.getState().toggleOverlay('bathy');

    // THEN: it lands back off
    expect(useStore.getState().overlays.find((row) => row.id === 'bathy')?.on).toBe(false);
  });

  it('adds dropped tiff rows enabled and removable, and removes them', () => {
    // GIVEN: a dropped file row
    // WHEN: adding then removing it
    useStore
      .getState()
      .addTiffOverlays([
        { id: 'tiff-1', name: 'survey_pass2', source: 'survey_pass2.tif · GeoTIFF · dropped' },
      ]);
    const added = useStore.getState().overlays.find((row) => row.id === 'tiff-1');

    // THEN: the row is a LOCAL, enabled, removable tiff row
    expect(added).toMatchObject({ type: 'tiff', badge: 'LOCAL', on: true, removable: true });

    useStore.getState().removeOverlay('tiff-1');
    expect(useStore.getState().overlays.some((row) => row.id === 'tiff-1')).toBe(false);
  });

  it('adds a tile service row with auth marker in the source line', () => {
    // GIVEN: form input with an auth token
    // WHEN: adding the service
    useStore.getState().addServiceOverlay({
      name: 'tiles.example.com',
      url: 'https://tiles.example.com/{z}/{x}/{y}.png',
      auth: 'key=abc',
    });

    // THEN: the row is ONLINE, enabled, removable and notes the auth
    const row = useStore.getState().overlays.find((r) => r.type === 'service' && r.removable);
    expect(row).toMatchObject({
      name: 'tiles.example.com',
      badge: 'ONLINE',
      on: true,
      removable: true,
      url: 'https://tiles.example.com/{z}/{x}/{y}.png',
      auth: 'key=abc',
      source: 'https://tiles.example.com/{z}/{x}/{y}.png · auth ✓',
    });
  });

  it('omits the auth marker when no auth is given', () => {
    // GIVEN: form input without an auth token
    // WHEN: adding the service
    useStore.getState().addServiceOverlay({
      name: 'tiles.example.com',
      url: 'https://tiles.example.com/t',
      auth: '',
    });

    // THEN: the source line is just the URL
    const row = useStore.getState().overlays.find((r) => r.type === 'service' && r.removable);
    expect(row?.source).toBe('https://tiles.example.com/t');
  });

  it('persists built-ins and custom services but never file-backed tiff rows', () => {
    // GIVEN: one dropped tiff and one custom service on top of the seeds
    useStore
      .getState()
      .addTiffOverlays([{ id: 'tiff-1', name: 'drop', source: 'drop.tif · GeoTIFF · dropped' }]);
    useStore.getState().addServiceOverlay({
      name: 'tiles.example.com',
      url: 'https://tiles.example.com/t',
      auth: '',
    });

    // WHEN: computing the persisted subset
    const persisted = persistableOverlays(useStore.getState().overlays);

    // THEN: the tiff row is excluded, seeds and the service survive
    expect(persisted.some((row) => row.id === 'tiff-1')).toBe(false);
    expect(persisted.map((row) => row.type)).toEqual(['tiff', 'tiff', 'service', 'service']);
  });

  it('rehydrates built-in on/off state and appends persisted custom services', () => {
    // GIVEN: persisted rows flipping the seeds and adding a custom service
    const persisted = [{ id: 'survey', on: false }, { id: 'bathy', on: true }, CUSTOM_SERVICE];

    // WHEN: merging against fresh seeds
    const merged = mergePersistedOverlays(persisted);

    // THEN: seed flags apply, seed content is canonical, the service is appended
    expect(merged.map((row) => row.id)).toEqual(['survey', 'bathy', 'enc', 'service-persisted-1']);
    expect(merged.find((row) => row.id === 'survey')?.on).toBe(false);
    expect(merged.find((row) => row.id === 'bathy')?.on).toBe(true);
    expect(merged.find((row) => row.id === 'enc')?.on).toBe(false);
    expect(merged.find((row) => row.id === 'service-persisted-1')).toMatchObject(CUSTOM_SERVICE);
  });

  it('falls back to the seeds for missing or malformed persisted data', () => {
    // GIVEN: no persisted overlays / garbage persisted overlays
    // WHEN: merging
    // THEN: the pristine seeds come back
    expect(mergePersistedOverlays(undefined)).toEqual(seedOverlays());
    expect(mergePersistedOverlays('junk')).toEqual(seedOverlays());
    expect(mergePersistedOverlays([{ bogus: true }, 42])).toEqual(seedOverlays());
  });
});
