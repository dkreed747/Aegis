import { useSyncExternalStore } from 'react';

import { scheduleFrame } from '@/lib/raf';
import { ChannelRing } from '@/telemetry/ChannelRing';
import type { RingSample } from '@/telemetry/ChannelRing';
import type { PoseDoc, TickEvent } from '@/transport/wire';

export interface LatestPose {
  lat: number | null;
  lon: number | null;
  hdgTrue: number | null;
  course: number | null;
  depth: number | null;
  alt: number | null;
  roll: number | null;
  pitch: number | null;
  ageMs: number | null;
}

const POSE_FIELDS = [
  'lat',
  'lon',
  'hdgTrue',
  'course',
  'depth',
  'alt',
  'roll',
  'pitch',
  'ageMs',
] as const;

function emptyPose(): LatestPose {
  return {
    lat: null,
    lon: null,
    hdgTrue: null,
    course: null,
    depth: null,
    alt: null,
    roll: null,
    pitch: null,
    ageMs: null,
  };
}

export class TelemetryBus {
  readonly latestPose: LatestPose = emptyPose();

  private readonly rings = new Map<string, ChannelRing>();
  private poseIndex: Record<string, number> = {};
  private channelOrder: string[] = [];
  private version = 0;
  private readonly listeners = new Set<() => void>();
  private readonly notifyListeners = (): void => {
    this.version += 1;
    for (const listener of this.listeners) {
      listener();
    }
  };

  bind(poseIndex: Record<string, number>, channelOrder: string[]): void {
    this.poseIndex = poseIndex;
    this.channelOrder = [...channelOrder];
    for (const id of channelOrder) {
      if (!this.rings.has(id)) {
        this.rings.set(id, new ChannelRing());
      }
    }
    for (const id of [...this.rings.keys()]) {
      if (!channelOrder.includes(id)) {
        this.rings.delete(id);
      }
    }
  }

  pushTick(tick: TickEvent): void {
    const p = tick.p;
    for (const field of POSE_FIELDS) {
      if (p === null) {
        this.latestPose[field] = null;
      } else {
        const idx = this.poseIndex[field];
        this.latestPose[field] = idx === undefined ? null : (p[idx] ?? null);
      }
    }
    const c = tick.c;
    if (c != null) {
      for (let i = 0; i < this.channelOrder.length; i += 1) {
        const id = this.channelOrder[i];
        if (id !== undefined) {
          this.rings.get(id)?.push(tick.t, c[i] ?? null);
        }
      }
    }
    this.scheduleNotify();
  }

  seedPose(pose: PoseDoc | null | undefined): void {
    if (pose == null) {
      return;
    }
    this.latestPose.lat = pose.lat ?? null;
    this.latestPose.lon = pose.lon ?? null;
    this.latestPose.hdgTrue = pose.hdgTrue ?? null;
    this.latestPose.course = pose.course ?? null;
    this.latestPose.depth = pose.depth ?? null;
    this.latestPose.alt = pose.alt ?? null;
    this.latestPose.roll = pose.roll ?? null;
    this.latestPose.pitch = pose.pitch ?? null;
    this.latestPose.ageMs = pose.ageMs ?? null;
    this.scheduleNotify();
  }

  seedChannel(id: string, ts: ArrayLike<number>, vs: ArrayLike<number | null>): void {
    this.rings.get(id)?.seed(ts, vs);
    this.scheduleNotify();
  }

  ring(id: string): ChannelRing | undefined {
    return this.rings.get(id);
  }

  latestChannel(id: string): RingSample | null {
    return this.rings.get(id)?.latest() ?? null;
  }

  clear(): void {
    Object.assign(this.latestPose, emptyPose());
    for (const ring of this.rings.values()) {
      ring.clear();
    }
    this.scheduleNotify();
  }

  subscribe(listener: () => void): () => void {
    this.listeners.add(listener);
    return () => {
      this.listeners.delete(listener);
    };
  }

  getVersion(): number {
    return this.version;
  }

  private scheduleNotify(): void {
    scheduleFrame(this.notifyListeners);
  }
}

export const telemetryBus = new TelemetryBus();

export function useTelemetry(bus: TelemetryBus = telemetryBus): TelemetryBus {
  useSyncExternalStore(
    (cb) => bus.subscribe(cb),
    () => bus.getVersion(),
  );
  return bus;
}
