import { makeEnuOrigin, toEnu } from '@/geo/enu';
import type { EnuOrigin } from '@/geo/enu';

const MIN_MOVE_M = 0.5;
const MAX_GAP_MS = 2000;
const CAP = 5000;

export class BreadcrumbAccumulator {
  private originValue: EnuOrigin | null = null;
  private points: [number, number][] = [];
  private lastLat = 0;
  private lastLon = 0;
  private lastTMs = 0;
  private versionValue = 0;

  push(lat: number | null | undefined, lon: number | null | undefined, tMs: number): void {
    if (lat == null || lon == null || !Number.isFinite(lat) || !Number.isFinite(lon)) {
      return;
    }
    if (this.originValue === null) {
      this.originValue = makeEnuOrigin(lat, lon);
    } else if (this.points.length > 0) {
      const prev = toEnu(this.originValue, this.lastLat, this.lastLon);
      const next = toEnu(this.originValue, lat, lon);
      const movedM = Math.hypot(next.e - prev.e, next.n - prev.n);
      if (movedM < MIN_MOVE_M && tMs - this.lastTMs < MAX_GAP_MS) {
        return;
      }
    }
    this.points.push([lon, lat]);
    if (this.points.length > CAP) {
      this.points.splice(0, this.points.length - CAP);
    }
    this.lastLat = lat;
    this.lastLon = lon;
    this.lastTMs = tMs;
    this.versionValue += 1;
  }

  positions(): ReadonlyArray<[number, number]> {
    return this.points;
  }

  origin(): EnuOrigin | null {
    return this.originValue;
  }

  version(): number {
    return this.versionValue;
  }

  clear(): void {
    if (this.points.length === 0 && this.originValue === null) {
      return;
    }
    this.points = [];
    this.originValue = null;
    this.versionValue += 1;
  }
}

export const breadcrumbs = new BreadcrumbAccumulator();
