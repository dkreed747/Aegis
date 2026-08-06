const EM_DASH = '—';

export function fmtAge(seconds: number | null | undefined): string {
  if (seconds == null || seconds < 0) {
    return EM_DASH;
  }
  return seconds < 1 ? `${seconds.toFixed(2)} s` : `${seconds.toFixed(1)} s`;
}

function fmtFixed(v: number | null | undefined, digits: number): string {
  return v == null ? EM_DASH : v.toFixed(digits);
}

export function fmtCoord(v: number | null | undefined): string {
  return fmtFixed(v, 6);
}

export function fmtHeading(v: number | null | undefined): string {
  return fmtFixed(v, 1);
}

export function fmtSpeed(v: number | null | undefined): string {
  return fmtFixed(v, 2);
}

export function fmtMeters1(v: number | null | undefined): string {
  return fmtFixed(v, 1);
}

export function fmtAngle2(v: number | null | undefined): string {
  return fmtFixed(v, 2);
}

export function fmtWaypointPos(lat: number, lon: number): string {
  return `${lat.toFixed(4)}, ${lon.toFixed(4)}`;
}

function pad2(n: number): string {
  return String(n).padStart(2, '0');
}

export function fmtEtaZ(epochMs: number): string {
  const d = new Date(epochMs);
  return `${pad2(d.getUTCHours())}:${pad2(d.getUTCMinutes())}Z`;
}

export function fmtClockZ(epochMs: number): string {
  const d = new Date(epochMs);
  return `${pad2(d.getUTCHours())}:${pad2(d.getUTCMinutes())}:${pad2(d.getUTCSeconds())}Z`;
}

export function fmtChannelValue(v: number | null | undefined, unit: string): string {
  if (v == null) {
    return EM_DASH;
  }
  const n = v.toFixed(2);
  return unit === 'deg' || unit === '°' ? `${n}°` : `${n} ${unit}`;
}

export type ElevationRef = 'DEPTH' | 'AGL' | 'ASF' | 'MSL' | 'GEODETIC';

export interface Elevation {
  value: number;
  ref: ElevationRef;
}

export function fmtElevation({ value, ref }: Elevation): string {
  const n = value.toFixed(1).replace(/\.0$/, '');
  switch (ref) {
    case 'DEPTH':
      return `${n} m depth`;
    case 'ASF':
      return `${n} m above floor`;
    case 'AGL':
      return `${n} m above ground`;
    case 'MSL':
      return `${n} m MSL`;
    case 'GEODETIC':
      return `${n} m ellipsoid`;
  }
}
