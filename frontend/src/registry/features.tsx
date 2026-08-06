import { tessellateEllipse } from '@/geo/ellipse';
import type { LayerTokens } from '@/theme/themes';
import type { FeatureShape, WireFeature } from '@/transport/wire';
import type { Feature, FeatureCollection, Position } from 'geojson';

export interface FeatureMapStyle {
  color: string;
  fillOpacity: number;
  dashed: boolean;
}

export interface FeatureRendererEntry {
  mapStyle?: (feature: WireFeature, tokens: LayerTokens) => Partial<FeatureMapStyle>;
  detailFormatter?: (feature: WireFeature) => [string, string][];
}

const RENDERERS = new Map<string, FeatureRendererEntry>();

export function registerFeatureRenderer(kindId: string, entry: FeatureRendererEntry): void {
  RENDERERS.set(kindId, entry);
}

export function getFeatureRenderer(kindId: string): FeatureRendererEntry | undefined {
  return RENDERERS.get(kindId);
}

registerFeatureRenderer('conditional', {});
registerFeatureRenderer('objective', {});

const LINE_WIDTH_PX = 1.5;
const SELECTED_LINE_WIDTH_PX = 3;
const SELECTED_FILL_BONUS = 0.02;

function defaultStyle(feature: WireFeature, tokens: LayerTokens): FeatureMapStyle {
  switch (feature.styleHint) {
    case 'keepIn':
      return { color: tokens.green, fillOpacity: 0.06, dashed: false };
    case 'keepOut':
      return { color: tokens.red, fillOpacity: 0.07, dashed: true };
    case 'route':
      return { color: tokens.blue, fillOpacity: 0, dashed: false };
    case 'area':
      return { color: tokens.amber, fillOpacity: 0.05, dashed: false };
    default:
      return { color: tokens.ink, fillOpacity: 0.04, dashed: false };
  }
}

// Unknown kindIds fall through to the default style: features always draw (fail-open).
export function resolveFeatureStyle(feature: WireFeature, tokens: LayerTokens): FeatureMapStyle {
  const base = defaultStyle(feature, tokens);
  const overrides = RENDERERS.get(feature.kindId)?.mapStyle?.(feature, tokens);
  return overrides === undefined ? base : { ...base, ...overrides };
}

export function featureDetails(feature: WireFeature): [string, string][] {
  const formatter = RENDERERS.get(feature.kindId)?.detailFormatter;
  return formatter === undefined ? (feature.details ?? []) : formatter(feature);
}

function closedRing(points: readonly [number, number][]): Position[] {
  const ring: Position[] = points.map((p) => [p[1], p[0]]);
  const first = ring[0];
  const last = ring[ring.length - 1];
  if (first !== undefined && last !== undefined && (first[0] !== last[0] || first[1] !== last[1])) {
    ring.push([first[0] ?? 0, first[1] ?? 0]);
  }
  return ring;
}

function shapeGeometry(shape: FeatureShape): Feature['geometry'] | null {
  switch (shape.type) {
    case 'polygon': {
      const ring = closedRing(shape.points);
      return ring.length < 4 ? null : { type: 'Polygon', coordinates: [ring] };
    }
    case 'ellipse': {
      const ring = tessellateEllipse(
        shape.center[0],
        shape.center[1],
        shape.directionDeg,
        shape.semiMajorM,
        shape.semiMinorM,
      ).map((p): Position => [p.lon, p.lat]);
      return { type: 'Polygon', coordinates: [ring] };
    }
    case 'polyline': {
      const coordinates: Position[] = shape.points.map((p) => [p[1], p[0]]);
      return coordinates.length < 2 ? null : { type: 'LineString', coordinates };
    }
    case 'point':
      return { type: 'Point', coordinates: [shape.position[1], shape.position[0]] };
  }
}

// DefaultFeatureRenderer: any feature's shapes[] become map geometry; decoded:false
// features contribute none (they still appear in the zones list).
export function renderFeatureGeoJson(
  feature: WireFeature,
  style: FeatureMapStyle,
  selected: boolean,
): Feature[] {
  if (!feature.decoded) {
    return [];
  }
  const properties = {
    fid: feature.id,
    color: style.color,
    fillOpacity: style.fillOpacity + (selected ? SELECTED_FILL_BONUS : 0),
    lineWidth: selected ? SELECTED_LINE_WIDTH_PX : LINE_WIDTH_PX,
    dashed: style.dashed ? 1 : 0,
  };
  const rendered: Feature[] = [];
  for (const shape of feature.shapes) {
    const geometry = shapeGeometry(shape);
    if (geometry !== null) {
      rendered.push({ type: 'Feature', properties: { ...properties }, geometry });
    }
  }
  return rendered;
}

export function buildFeatureCollection(
  features: readonly WireFeature[],
  selectedId: string | null,
  tokens: LayerTokens,
): FeatureCollection {
  const rendered: Feature[] = [];
  for (const feature of features) {
    const style = resolveFeatureStyle(feature, tokens);
    rendered.push(...renderFeatureGeoJson(feature, style, feature.id === selectedId));
  }
  return { type: 'FeatureCollection', features: rendered };
}
