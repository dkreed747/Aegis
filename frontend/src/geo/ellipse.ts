import { fromEnu, makeEnuOrigin } from '@/geo/enu';
import type { LatLon } from '@/geo/enu';

export const ELLIPSE_SEGMENTS = 64;

const DEG = Math.PI / 180;

// directionDeg is the compass bearing of the semi-major axis (clockwise from north).
export function tessellateEllipse(
  centerLat: number,
  centerLon: number,
  directionDeg: number,
  semiMajorM: number,
  semiMinorM: number,
  segments: number = ELLIPSE_SEGMENTS,
): LatLon[] {
  const origin = makeEnuOrigin(centerLat, centerLon);
  const majorE = Math.sin(directionDeg * DEG);
  const majorN = Math.cos(directionDeg * DEG);
  const ring: LatLon[] = [];
  for (let i = 0; i < segments; i += 1) {
    const theta = (2 * Math.PI * i) / segments;
    const alongMajor = semiMajorM * Math.cos(theta);
    const alongMinor = semiMinorM * Math.sin(theta);
    const e = alongMajor * majorE + alongMinor * majorN;
    const n = alongMajor * majorN - alongMinor * majorE;
    ring.push(fromEnu(origin, e, n));
  }
  const first = ring[0];
  if (first !== undefined) {
    ring.push({ lat: first.lat, lon: first.lon });
  }
  return ring;
}
