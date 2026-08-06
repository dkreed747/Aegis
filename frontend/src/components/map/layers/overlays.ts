import { FEATURES_FILL_LAYER_ID } from '@/components/map/layers/features';
import type { MapLibreMap } from '@/components/map/MapLibreMap';
import { buildTileUrl } from '@/lib/tileService';
import type { OverlayRow } from '@/store/overlaysSlice';

export const OVERLAY_BEFORE_LAYER_ID = FEATURES_FILL_LAYER_ID;

// Reconciles overlay rows against attached map sources. Tiff sources attach
// asynchronously via the GeoTIFF pipeline; rows without a source (demo rows,
// still-parsing drops) toggle state only.
export function syncOverlayLayers(map: MapLibreMap, rows: readonly OverlayRow[]): void {
  const wanted = new Set(rows.map((row) => row.id));
  for (const id of map.overlayIds()) {
    if (!wanted.has(id)) {
      map.removeOverlay(id);
    }
  }
  for (const row of rows) {
    if (row.type === 'service' && row.url !== undefined && !map.hasOverlay(row.id)) {
      map.addRasterTiles(row.id, buildTileUrl(row.url, row.auth), OVERLAY_BEFORE_LAYER_ID);
    }
    if (map.hasOverlay(row.id)) {
      map.setOverlayVisible(row.id, row.on);
    }
  }
}
