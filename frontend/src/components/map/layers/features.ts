import type { MapLibreMap } from '@/components/map/MapLibreMap';
import { buildFeatureCollection } from '@/registry/features';
import type { LayerTokens } from '@/theme/themes';
import type { WireFeature } from '@/transport/wire';

export const FEATURES_SOURCE_ID = 'features';
export const FEATURES_FILL_LAYER_ID = 'features-fill';
export const FEATURES_LINE_SOLID_LAYER_ID = 'features-line-solid';
export const FEATURES_LINE_DASHED_LAYER_ID = 'features-line-dashed';
export const FEATURES_POINT_LAYER_ID = 'features-point';

const KEEP_OUT_DASH: number[] = [6, 4];
const POINT_RADIUS_PX = 4.5;

// Installed after the graticule and before the breadcrumb, so mission geometry
// sits under the track and ownship per the design z-order.
export function installFeaturesLayer(map: MapLibreMap): void {
  map.addGeoJsonSource(FEATURES_SOURCE_ID);
  map.addDataDrivenFillLayer(FEATURES_FILL_LAYER_ID, FEATURES_SOURCE_ID);
  map.addDataDrivenLineLayer(FEATURES_LINE_SOLID_LAYER_ID, FEATURES_SOURCE_ID);
  map.addDataDrivenLineLayer(FEATURES_LINE_DASHED_LAYER_ID, FEATURES_SOURCE_ID, KEEP_OUT_DASH);
  map.addDataDrivenCircleLayer(FEATURES_POINT_LAYER_ID, FEATURES_SOURCE_ID, POINT_RADIUS_PX);
}

export function updateFeaturesLayer(
  map: MapLibreMap,
  features: readonly WireFeature[],
  selectedId: string | null,
  tokens: LayerTokens,
): void {
  map.setGeoJsonData(FEATURES_SOURCE_ID, buildFeatureCollection(features, selectedId, tokens));
}
