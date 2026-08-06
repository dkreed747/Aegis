import type { WireFeature, WireObjective, WirePayload } from '@/transport/wire';

export type MissionTone = 'green' | 'amber' | 'red' | 'muted' | 'faint';

export function objectiveKindLabel(objective: WireObjective): string {
  const topic = objective.specializationTopic;
  if (topic === undefined || topic === '') {
    return 'Objective';
  }
  const last = topic.split('::').pop() ?? topic;
  return last.replace(/Type$/, '');
}

const SHORT_ID_CHARS = 8;

export function objectiveShortName(objective: WireObjective): string {
  if (objective.name !== undefined && objective.name !== '') {
    return objective.name;
  }
  return objective.objectiveId.slice(0, SHORT_ID_CHARS);
}

export function objectiveStatusTone(state: string): MissionTone {
  switch (state) {
    case 'EXECUTING':
      return 'green';
    case 'PAUSED':
      return 'amber';
    case 'FAILED':
      return 'red';
    default:
      return 'muted';
  }
}

export function objectiveProgress(objective: WireObjective, nowMs: number): number | null {
  const { startMs, endMs } = objective;
  if (startMs === undefined || endMs === undefined || endMs <= startMs) {
    return null;
  }
  return Math.min(1, Math.max(0, (nowMs - startMs) / (endMs - startMs)));
}

export interface ZoneStatus {
  word: string;
  tone: MissionTone;
}

export function zoneStatus(feature: WireFeature): ZoneStatus {
  if (!feature.decoded) {
    return { word: 'NOT DECODED', tone: 'faint' };
  }
  if (feature.styleHint === 'keepIn') {
    return { word: 'KEEP-IN', tone: 'green' };
  }
  if (feature.styleHint === 'keepOut') {
    return { word: 'KEEP-OUT', tone: 'red' };
  }
  return { word: feature.styleHint.toUpperCase(), tone: 'muted' };
}

export function payloadDisplayName(payload: WirePayload): string {
  if (payload.name !== undefined) {
    const segment = payload.name
      .split('/')
      .filter((part) => part !== '')
      .pop();
    if (segment !== undefined && segment !== '') {
      return segment.toUpperCase();
    }
  }
  return 'PAYLOAD';
}

export function payloadStatusTone(state: string): MissionTone {
  switch (state) {
    case 'ACTIVE':
      return 'green';
    case 'OFFLINE':
      return 'faint';
    case 'ERROR':
      return 'red';
    default:
      return 'muted';
  }
}
