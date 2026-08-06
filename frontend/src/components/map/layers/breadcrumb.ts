import { EMPTY_FEATURE_COLLECTION } from '@/components/map/MapLibreMap';
import type { MapLibreMap } from '@/components/map/MapLibreMap';
import type { LayerTokens } from '@/theme/themes';
import type { FeatureCollection } from 'geojson';

export const BREADCRUMB_SOURCE_ID = 'breadcrumb';
export const BREADCRUMB_LAYER_ID = 'breadcrumb-line';

const LINE_WIDTH_PX = 2;

export function installBreadcrumbLayer(map: MapLibreMap, tokens: LayerTokens): void {
  map.addGeoJsonSource(BREADCRUMB_SOURCE_ID);
  map.addLineLayer(BREADCRUMB_LAYER_ID, BREADCRUMB_SOURCE_ID, {
    color: tokens.blue,
    widthPx: LINE_WIDTH_PX,
  });
  map.registerThemer((next) => {
    map.setLineColor(BREADCRUMB_LAYER_ID, next.blue);
  });
}

export function updateBreadcrumbLayer(
  map: MapLibreMap,
  positions: ReadonlyArray<[number, number]>,
): void {
  if (positions.length < 2) {
    map.setGeoJsonData(BREADCRUMB_SOURCE_ID, EMPTY_FEATURE_COLLECTION);
    return;
  }
  const data: FeatureCollection = {
    type: 'FeatureCollection',
    features: [
      {
        type: 'Feature',
        properties: {},
        geometry: { type: 'LineString', coordinates: positions.map((p) => [p[0], p[1]]) },
      },
    ],
  };
  map.setGeoJsonData(BREADCRUMB_SOURCE_ID, data);
}
