export interface EnuOrigin {
  lat: number;
  lon: number;
  metersPerDegLat: number;
  parallelRadiusM: number;
}

export interface EnuPoint {
  e: number;
  n: number;
}

export interface LatLon {
  lat: number;
  lon: number;
}

const WGS84_A = 6378137.0;
const WGS84_E2 = 0.0066943799901413165;
const DEG = Math.PI / 180;

export function makeEnuOrigin(lat: number, lon: number): EnuOrigin {
  const sinLat = Math.sin(lat * DEG);
  const w2 = 1 - WGS84_E2 * sinLat * sinLat;
  const meridionalRadius = (WGS84_A * (1 - WGS84_E2)) / (w2 * Math.sqrt(w2));
  const primeVerticalRadius = WGS84_A / Math.sqrt(w2);
  return {
    lat,
    lon,
    metersPerDegLat: meridionalRadius * DEG,
    parallelRadiusM: primeVerticalRadius,
  };
}

// East scale uses the origin-to-point midpoint parallel: <0.1 m vs geodesic under 10 km.
function metersPerDegLon(origin: EnuOrigin, lat: number): number {
  const midLat = (origin.lat + lat) / 2;
  return origin.parallelRadiusM * Math.cos(midLat * DEG) * DEG;
}

export function toEnu(origin: EnuOrigin, lat: number, lon: number): EnuPoint {
  return {
    e: (lon - origin.lon) * metersPerDegLon(origin, lat),
    n: (lat - origin.lat) * origin.metersPerDegLat,
  };
}

export function fromEnu(origin: EnuOrigin, e: number, n: number): LatLon {
  const lat = origin.lat + n / origin.metersPerDegLat;
  return {
    lat,
    lon: origin.lon + e / metersPerDegLon(origin, lat),
  };
}
