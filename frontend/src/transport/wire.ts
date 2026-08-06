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

export interface ConfigDoc {
  v: number;
  capabilities: ConfigCapabilities;
  channels: ConfigChannel[];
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
  liveness?: string;
  stale?: boolean;
  ageMs?: number;
  writers?: number;
  aliveWriters?: number;
  samples?: number;
  lost?: number;
}

export interface HealthDoc {
  fresh: number;
  total: number;
  topics: HealthTopicRow[];
}

export interface SnapshotDoc {
  v: number;
  tMs?: number;
  serverMs?: number;
  seq?: number;
  snapshotSeq?: number;
  vehicle: { id: string; name: string };
  pose?: PoseDoc | null;
  health?: HealthDoc;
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
  min?: number[];
  max?: number[];
  v?: number[];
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
