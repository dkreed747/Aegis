import polylabel from 'polylabel';

import { tessellateEllipse } from '@/geo/ellipse';
import type { LatLon } from '@/geo/enu';
import type { FeatureShape, WireFeature } from '@/transport/wire';

const POLYLABEL_PRECISION_DEG = 0.00001;
const DEG = Math.PI / 180;

type LonLatRing = [number, number][];

function shapeRing(shape: FeatureShape): LonLatRing | null {
  if (shape.type === 'polygon') {
    return shape.points.length < 3 ? null : shape.points.map((p) => [p[1], p[0]]);
  }
  if (shape.type === 'ellipse') {
    return tessellateEllipse(
      shape.center[0],
      shape.center[1],
      shape.directionDeg,
      shape.semiMajorM,
      shape.semiMinorM,
    ).map((p) => [p.lon, p.lat]);
  }
  return null;
}

// Planar shoelace with a cos(lat) east scale: only used to rank shapes by size.
function ringArea(ring: LonLatRing): number {
  const firstLat = ring[0]?.[1] ?? 0;
  const cosLat = Math.cos(firstLat * DEG);
  let sum = 0;
  for (let i = 0; i < ring.length; i += 1) {
    const a = ring[i];
    const b = ring[(i + 1) % ring.length];
    if (a !== undefined && b !== undefined) {
      sum += a[0] * cosLat * b[1] - b[0] * cosLat * a[1];
    }
  }
  return Math.abs(sum / 2);
}

export function largestShapeRing(feature: WireFeature): LonLatRing | null {
  let best: LonLatRing | null = null;
  let bestArea = -1;
  for (const shape of feature.shapes) {
    const ring = shapeRing(shape);
    if (ring !== null) {
      const area = ringArea(ring);
      if (area > bestArea) {
        best = ring;
        bestArea = area;
      }
    }
  }
  return best;
}

export function featureLabelAnchor(feature: WireFeature): LatLon | null {
  const ring = largestShapeRing(feature);
  if (ring !== null) {
    const pole = polylabel([ring], POLYLABEL_PRECISION_DEG);
    return { lat: pole[1], lon: pole[0] };
  }
  for (const shape of feature.shapes) {
    if (shape.type === 'point') {
      return { lat: shape.position[0], lon: shape.position[1] };
    }
    if (shape.type === 'polyline') {
      const mid = shape.points[Math.floor(shape.points.length / 2)];
      if (mid !== undefined) {
        return { lat: mid[0], lon: mid[1] };
      }
    }
  }
  return null;
}
