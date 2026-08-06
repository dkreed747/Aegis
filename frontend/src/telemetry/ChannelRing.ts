export const RING_CAPACITY = 8192;

export interface RingSample {
  t: number;
  v: number | null;
}

export class ChannelRing {
  private readonly tBuf: Float64Array;
  private readonly vBuf: Float64Array;
  private readonly capacity: number;
  private head = 0;
  private len = 0;

  constructor(capacity: number = RING_CAPACITY) {
    this.capacity = capacity;
    this.tBuf = new Float64Array(capacity);
    this.vBuf = new Float64Array(capacity);
  }

  get length(): number {
    return this.len;
  }

  push(t: number, v: number | null): void {
    this.tBuf[this.head] = t;
    this.vBuf[this.head] = v ?? Number.NaN;
    this.head = (this.head + 1) % this.capacity;
    if (this.len < this.capacity) {
      this.len += 1;
    }
  }

  seed(ts: ArrayLike<number>, vs: ArrayLike<number | null>): void {
    const liveCount = this.len;
    const liveT = new Float64Array(liveCount);
    const liveV = new Float64Array(liveCount);
    this.snapshotInto(liveT, liveV);

    const firstLiveT = liveCount > 0 ? (liveT[0] as number) : Number.POSITIVE_INFINITY;
    this.head = 0;
    this.len = 0;
    for (let i = 0; i < ts.length; i += 1) {
      const t = ts[i] as number;
      if (t < firstLiveT) {
        this.push(t, vs[i] ?? null);
      }
    }
    for (let i = 0; i < liveCount; i += 1) {
      const v = liveV[i] as number;
      this.push(liveT[i] as number, Number.isNaN(v) ? null : v);
    }
  }

  snapshotInto(tOut: Float64Array, vOut: Float64Array): number {
    const count = Math.min(this.len, tOut.length, vOut.length);
    const start = (this.head - count + this.capacity) % this.capacity;
    for (let i = 0; i < count; i += 1) {
      const idx = (start + i) % this.capacity;
      tOut[i] = this.tBuf[idx] as number;
      vOut[i] = this.vBuf[idx] as number;
    }
    return count;
  }

  latest(): RingSample | null {
    if (this.len === 0) {
      return null;
    }
    const idx = (this.head - 1 + this.capacity) % this.capacity;
    const raw = this.vBuf[idx] as number;
    return { t: this.tBuf[idx] as number, v: Number.isNaN(raw) ? null : raw };
  }

  clear(): void {
    this.head = 0;
    this.len = 0;
  }
}
