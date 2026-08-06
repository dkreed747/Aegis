import type { Elevation } from '@/lib/format';

export interface ConfigChannel {
  i: number;
  id: string;
  label: string;
  unit: string;
  precision: number;
}

export interface ConfigCapabilities {
  live: boolean;
  replay: boolean;
  tickHz: number;
  heartbeatMs: number;
  maxSessions: number;
}

export interface ConfigTopicRow {
  id: string;
  topic: string;
  type: string;
  staleAfterS: number;
  lateJoin: boolean;
  configured: boolean;
  supported: boolean;
}

export interface ConfigSpecializations {
  registered: string[];
  seen: string[];
}

export interface ConfigDoc {
  v: number;
  capabilities: ConfigCapabilities;
  channels: ConfigChannel[];
  topics?: ConfigTopicRow[];
  specializations?: ConfigSpecializations;
}

export type VehicleStatus = 'ACTIVE' | 'STALE' | 'OFFLINE';

export interface VehicleRow {
  id: string;
  parentId?: string;
  name: string;
  status: VehicleStatus;
}

export interface VehiclesDoc {
  v: number;
  tMs?: number;
  vehicles: VehicleRow[];
}

export interface PoseDoc {
  tMs?: number;
  lat?: number | null;
  lon?: number | null;
  hdgTrue?: number | null;
  course?: number | null;
  roll?: number | null;
  pitch?: number | null;
  yaw?: number | null;
  depth?: number | null;
  alt?: number | null;
  ageMs?: number | null;
}

export interface HealthTopicRow {
  id: string;
  topic?: string;
  type?: string;
  configured?: boolean;
  liveness?: string;
  stale?: boolean;
  ageMs?: number;
  writers?: number;
  aliveWriters?: number;
  discoveredWriters?: number;
  samples?: number;
  lost?: number;
}

export interface HealthDoc {
  fresh: number;
  total: number;
  topics: HealthTopicRow[];
}

export type LatLonPair = [number, number];

export interface PolygonShape {
  type: 'polygon';
  points: LatLonPair[];
  lineKind?: string;
}

export interface PolylineShape {
  type: 'polyline';
  points: LatLonPair[];
}

export interface EllipseShape {
  type: 'ellipse';
  center: LatLonPair;
  directionDeg: number;
  semiMajorM: number;
  semiMinorM: number;
}

export interface PointShape {
  type: 'point';
  position: LatLonPair;
  label?: string;
  radiusM?: number;
}

export type FeatureShape = PolygonShape | PolylineShape | EllipseShape | PointShape;

export interface WireFeature {
  id: string;
  kindId: string;
  specializationTopic: string;
  label: string;
  styleHint: string;
  decoded: boolean;
  shapes: FeatureShape[];
  ceiling?: Elevation;
  floor?: Elevation;
  details?: [string, string][];
}

export interface WirePayload {
  id: string;
  name?: string;
  state: string;
  autoOffMode?: string;
  ageMs?: number;
}

export interface WireObjective {
  missionId: string;
  objectiveId: string;
  taskId: string;
  state: string;
  name?: string;
  feedback: string;
  startMs?: number;
  endMs?: number;
  specializationTopic?: string;
  featureId?: string;
  ageMs: number;
}

export interface MissionStateContent {
  objective: WireObjective | null;
  objectives: WireObjective[];
  features: WireFeature[];
  payloads: WirePayload[];
}

export interface StateEventDoc {
  v: number;
  tMs?: number;
  seq?: number;
  stateSeq: number;
  vehicle?: { id: string; name?: string };
  objective?: WireObjective | null;
  objectives?: WireObjective[];
  features?: WireFeature[];
  payloads?: WirePayload[];
}

export interface SnapshotDoc {
  v: number;
  tMs?: number;
  serverMs?: number;
  seq?: number;
  snapshotSeq?: number;
  stateSeq?: number;
  vehicle: { id: string; name: string };
  pose?: PoseDoc | null;
  health?: HealthDoc;
  objective?: WireObjective | null;
  objectives?: WireObjective[];
  features?: WireFeature[];
  payloads?: WirePayload[];
}

export interface HelloRaw {
  v: number;
  sessionId: string;
  tMs?: number;
  serverMs?: number;
  seq?: number;
  snapshotSeq?: number;
  tickHz: number;
  heartbeatMs: number;
  mode: string;
  poseOrder: string[];
  channelOrder: string[];
}

export interface TickEvent {
  v: number;
  t: number;
  seq: number;
  p: (number | null)[] | null;
  c?: (number | null)[] | null;
}

export interface HealthEvent {
  v: number;
  seq?: number;
  health: HealthDoc;
}

export interface HistoryChannel {
  id: string;
  seq: number;
  t: number[];
  min?: (number | null)[];
  max?: (number | null)[];
  val?: (number | null)[];
}

export interface HistoryDoc {
  channels: HistoryChannel[];
}

export interface HistoryQuery {
  ids?: string[];
  fromMs?: number;
  toMs?: number;
  points?: number;
  agg?: 'minmax' | 'raw';
}

export interface ParsedHello {
  sessionId: string;
  tMs: number;
  seq: number;
  tickHz: number;
  heartbeatMs: number;
  mode: string;
  poseIndex: Record<string, number>;
  channelOrder: string[];
}

// Minmax buckets collapse to (min+max)/2: a lane plots one value per point, and the
// midpoint biases neither envelope edge.
export function historyChannelValues(channel: HistoryChannel): (number | null)[] {
  if (channel.val !== undefined) {
    return channel.val;
  }
  const min = channel.min;
  const max = channel.max;
  if (min === undefined || max === undefined) {
    return min ?? max ?? [];
  }
  const out: (number | null)[] = new Array<number | null>(channel.t.length);
  for (let i = 0; i < channel.t.length; i += 1) {
    const lo = min[i];
    const hi = max[i];
    out[i] =
      lo == null || hi == null || Number.isNaN(lo) || Number.isNaN(hi) ? null : (lo + hi) / 2;
  }
  return out;
}

export function parseHello(raw: HelloRaw): ParsedHello {
  const poseIndex: Record<string, number> = {};
  raw.poseOrder.forEach((name, i) => {
    if (!(name in poseIndex)) {
      poseIndex[name] = i;
    }
  });
  return {
    sessionId: raw.sessionId,
    tMs: raw.tMs ?? raw.serverMs ?? Date.now(),
    seq: raw.seq ?? raw.snapshotSeq ?? 0,
    tickHz: raw.tickHz,
    heartbeatMs: raw.heartbeatMs,
    mode: raw.mode,
    poseIndex,
    channelOrder: [...raw.channelOrder],
  };
}
