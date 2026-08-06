import { installFeaturesLayer } from '@/components/map/layers/features';
import { OVERLAY_BEFORE_LAYER_ID, syncOverlayLayers } from '@/components/map/layers/overlays';
import { MapLibreMap } from '@/components/map/MapLibreMap';
import type { OverlayCorners } from '@/components/map/MapLibreMap';
import { seedOverlays } from '@/store/overlaysSlice';
import type { OverlayRow } from '@/store/overlaysSlice';
import { LAYER_TOKENS } from '@/theme/themes';

import { MockMap } from '../../../../tests/setup/maplibre-gl-mock';

const CORNERS: OverlayCorners = [
  [-80.1, 42.3],
  [-80.0, 42.3],
  [-80.0, 42.2],
  [-80.1, 42.2],
];

function serviceRow(over: Partial<OverlayRow>): OverlayRow {
  return {
    id: 'svc',
    type: 'service',
    name: 'tiles.example.com',
    source: 'https://tiles.example.com/{z}/{x}/{y}.png',
    badge: 'ONLINE',
    on: true,
    removable: true,
    url: 'https://tiles.example.com/{z}/{x}/{y}.png',
    auth: '',
    ...over,
  };
}

function newMap(): { map: MapLibreMap; mock: MockMap } {
  MockMap.instances.length = 0;
  const map = new MapLibreMap(document.createElement('div'), LAYER_TOKENS.dark);
  installFeaturesLayer(map);
  const mock = MockMap.instances[0] as MockMap;
  return { map, mock };
}

describe('syncOverlayLayers', () => {
  it('attaches raster tiles with auth under the zones fill layer', () => {
    // GIVEN: a map with the features layers installed
    const { map, mock } = newMap();

    // WHEN: syncing an enabled service row that carries an auth token
    syncOverlayLayers(map, [serviceRow({ auth: 'key=abc' })]);

    // THEN: a 256px raster source exists with the auth appended
    expect(mock.getSource('overlay-svc')?.spec).toEqual({
      type: 'raster',
      tiles: ['https://tiles.example.com/{z}/{x}/{y}.png?key=abc'],
      tileSize: 256,
    });

    // THEN: its layer sits before the zones fill layer
    const ids = mock.layers.map((layer) => layer.id);
    expect(ids.indexOf('overlay-svc-layer')).toBeGreaterThanOrEqual(0);
    expect(ids.indexOf('overlay-svc-layer')).toBeLessThan(ids.indexOf('features-fill'));
  });

  it('removes only the layer when toggled off, keeping the source warm', () => {
    // GIVEN: an attached service overlay
    const { map, mock } = newMap();
    syncOverlayLayers(map, [serviceRow({})]);

    // WHEN: the row toggles off
    syncOverlayLayers(map, [serviceRow({ on: false })]);

    // THEN: the layer is gone but the source remains
    expect(mock.getLayer('overlay-svc-layer')).toBeUndefined();
    expect(mock.getSource('overlay-svc')).toBeDefined();

    // WHEN: the row toggles back on
    syncOverlayLayers(map, [serviceRow({})]);

    // THEN: the layer returns before the zones fill layer
    const ids = mock.layers.map((layer) => layer.id);
    expect(ids.indexOf('overlay-svc-layer')).toBeLessThan(ids.indexOf('features-fill'));
  });

  it('tears down layer and source when the row disappears', () => {
    // GIVEN: an attached service overlay
    const { map, mock } = newMap();
    syncOverlayLayers(map, [serviceRow({})]);

    // WHEN: syncing without the row
    syncOverlayLayers(map, []);

    // THEN: both layer and source are gone
    expect(mock.getLayer('overlay-svc-layer')).toBeUndefined();
    expect(mock.getSource('overlay-svc')).toBeUndefined();
    expect(map.hasOverlay('svc')).toBe(false);
  });

  it('attaches nothing for the built-in demo rows', () => {
    // GIVEN: the seeded demo rows (no files, no URLs)
    const { map, mock } = newMap();

    // WHEN: syncing them
    syncOverlayLayers(map, seedOverlays());

    // THEN: no overlay sources appear
    const overlaySources = [...mock.sources.keys()].filter((id) => id.startsWith('overlay-'));
    expect(overlaySources).toEqual([]);
    expect(map.overlayIds()).toEqual([]);
  });
});

describe('MapLibreMap.addImageOverlay', () => {
  it('draws the bitmap into a canvas source placed before the zones fill layer', () => {
    // GIVEN: a map with the features layers installed
    const { map, mock } = newMap();
    const bitmap = { width: 2, height: 2 } as unknown as ImageBitmap;

    // WHEN: attaching a decoded GeoTIFF bitmap
    map.addImageOverlay('tiff-1', bitmap, CORNERS, OVERLAY_BEFORE_LAYER_ID);

    // THEN: a static canvas source holds the corner coordinates
    const spec = mock.getSource('overlay-tiff-1')?.spec as {
      type: string;
      coordinates: OverlayCorners;
      animate: boolean;
      canvas: HTMLCanvasElement;
    };
    expect(spec.type).toBe('canvas');
    expect(spec.animate).toBe(false);
    expect(spec.coordinates).toEqual(CORNERS);
    expect(spec.canvas.width).toBe(2);

    // THEN: the raster layer sits before the zones fill layer
    const ids = mock.layers.map((layer) => layer.id);
    expect(ids.indexOf('overlay-tiff-1-layer')).toBeLessThan(ids.indexOf('features-fill'));
    expect(map.hasOverlay('tiff-1')).toBe(true);
  });
});
