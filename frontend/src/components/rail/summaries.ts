import { fmtEtaZ } from '@/lib/format';
import { objectiveProgress, payloadDisplayName } from '@/lib/mission';
import type { StoreState } from '@/store';

const EM_DASH = '—';
const PERCENT = 100;

export function objectiveSummary(state: StoreState): string {
  const objective = state.objective;
  if (objective === null) {
    return EM_DASH;
  }
  const progress = objectiveProgress(objective, Date.now() + state.clockSkewMs);
  if (progress === null) {
    return objective.state;
  }
  const eta = objective.endMs === undefined ? EM_DASH : fmtEtaZ(objective.endMs);
  return `${String(Math.round(progress * PERCENT))}% · ETA ${eta}`;
}

export function zonesSummary(state: StoreState): string {
  const zones = state.features.filter((f) => f.kindId === 'conditional');
  if (zones.length === 0) {
    return EM_DASH;
  }
  const keepIn = zones.filter((z) => z.styleHint === 'keepIn').length;
  const keepOut = zones.filter((z) => z.styleHint === 'keepOut').length;
  return `${String(keepIn)} keep-in · ${String(keepOut)} keep-out`;
}

export function payloadsSummary(state: StoreState): string {
  const first = state.payloads[0];
  if (first === undefined) {
    return EM_DASH;
  }
  return `${payloadDisplayName(first)} · ${first.state}`;
}
