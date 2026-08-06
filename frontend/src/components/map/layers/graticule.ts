import { EMPTY_FEATURE_COLLECTION } from '@/components/map/MapLibreMap';
import type { GeoBounds, MapLibreMap } from '@/components/map/MapLibreMap';
import { fromEnu, toEnu } from '@/geo/enu';
import type { EnuOrigin } from '@/geo/enu';
import { withAlpha } from '@/lib/color';
import type { LayerTokens } from '@/theme/themes';
import type { FeatureCollection, Position } from 'geojson';

export const GRATICULE_SOURCE_ID = 'graticule';
export const GRATICULE_LAYER_ID = 'graticule-lines';

const GRID_INK_ALPHA = 0.06;
const LINE_WIDTH_PX = 1;
const MAX_LINES_PER_AXIS = 200;

export interface GraticuleFrame {
  key: string;
  stepM: number;
  eValues: number[];
  nValues: number[];
  eMin: number;
  eMax: number;
  nMin: number;
  nMax: number;
}

function emptyFrame(stepM: number, key: string): GraticuleFrame {
  return { key, stepM, eValues: [], nValues: [], eMin: 0, eMax: 0, nMin: 0, nMax: 0 };
}

export function computeGraticuleFrame(
  origin: EnuOrigin,
  bounds: GeoBounds,
  stepM: number,
): GraticuleFrame {
  if (!Number.isFinite(stepM) || stepM <= 0) {
    return emptyFrame(stepM, `invalid:${String(stepM)}`);
  }
  const corners = [
    toEnu(origin, bounds.south, bounds.west),
    toEnu(origin, bounds.south, bounds.east),
    toEnu(origin, bounds.north, bounds.west),
    toEnu(origin, bounds.north, bounds.east),
  ];
  const es = corners.map((c) => c.e);
  const ns = corners.map((c) => c.n);
  const iMin = Math.floor(Math.min(...es) / stepM) - 1;
  const iMax = Math.ceil(Math.max(...es) / stepM) + 1;
  const jMin = Math.floor(Math.min(...ns) / stepM) - 1;
  const jMax = Math.ceil(Math.max(...ns) / stepM) + 1;
  if (iMax - iMin > MAX_LINES_PER_AXIS || jMax - jMin > MAX_LINES_PER_AXIS) {
    return emptyFrame(stepM, `overflow:${String(stepM)}`);
  }
  const eValues: number[] = [];
  for (let i = iMin; i <= iMax; i += 1) {
    eValues.push(i * stepM);
  }
  const nValues: number[] = [];
  for (let j = jMin; j <= jMax; j += 1) {
    nValues.push(j * stepM);
  }
  return {
    key: `${String(stepM)}:${String(iMin)}:${String(iMax)}:${String(jMin)}:${String(jMax)}`,
    stepM,
    eValues,
    nValues,
    eMin: iMin * stepM,
    eMax: iMax * stepM,
    nMin: jMin * stepM,
    nMax: jMax * stepM,
  };
}

export function buildGraticuleGeoJson(origin: EnuOrigin, frame: GraticuleFrame): FeatureCollection {
  const lines: Position[][] = [];
  for (const e of frame.eValues) {
    const bottom = fromEnu(origin, e, frame.nMin);
    const top = fromEnu(origin, e, frame.nMax);
    lines.push([
      [bottom.lon, bottom.lat],
      [top.lon, top.lat],
    ]);
  }
  for (const n of frame.nValues) {
    const left = fromEnu(origin, frame.eMin, n);
    const right = fromEnu(origin, frame.eMax, n);
    lines.push([
      [left.lon, left.lat],
      [right.lon, right.lat],
    ]);
  }
  return {
    type: 'FeatureCollection',
    features: [
      {
        type: 'Feature',
        properties: {},
        geometry: { type: 'MultiLineString', coordinates: lines },
      },
    ],
  };
}

export function installGraticuleLayer(map: MapLibreMap, tokens: LayerTokens): void {
  map.addGeoJsonSource(GRATICULE_SOURCE_ID);
  map.addLineLayer(GRATICULE_LAYER_ID, GRATICULE_SOURCE_ID, {
    color: withAlpha(tokens.ink, GRID_INK_ALPHA),
    widthPx: LINE_WIDTH_PX,
  });
  map.registerThemer((next) => {
    map.setLineColor(GRATICULE_LAYER_ID, withAlpha(next.ink, GRID_INK_ALPHA));
  });
}

export function clearGraticuleLayer(map: MapLibreMap): void {
  map.setGeoJsonData(GRATICULE_SOURCE_ID, EMPTY_FEATURE_COLLECTION);
}
