import type { ConfigTopicRow, HealthTopicRow } from '@/transport/wire';

// 'notProvided' and 'unsupported' are not faults: nothing on the bus publishes
// the topic, or we cannot decode its type. Collapsing them into the same red
// dot as 'stale' is what made the popover unreadable against a real stack.
export type DataSourceStatus =
  'live' | 'stale' | 'awaiting' | 'qosMismatch' | 'notProvided' | 'unsupported';

export interface DataSourceRow {
  id: string;
  configured: boolean;
  status: DataSourceStatus;
  ageMs: number | null;
}

export interface DataSourceSummary {
  fresh: number;
  total: number;
  //! Configured, but nothing on the bus publishes it. A deployment statement,
  //! not a vehicle fault, so it is counted apart rather than held against the
  //! ratio — otherwise a healthy stack reads as mostly broken purely because
  //! Aegis asks for more topics than this vehicle provides.
  notProvided: number;
  //! Discovered on the bus but not configured — counted apart so the headline
  //! ratio describes only topics Aegis actually reads.
  others: number;
}

function classify(
  unsupportedByConfig: boolean,
  health: HealthTopicRow | undefined,
): DataSourceStatus {
  const liveness = health?.liveness;
  if (unsupportedByConfig || liveness === 'UNSUPPORTED_TYPE') {
    return 'unsupported';
  }
  if (liveness === 'LIVE') {
    return 'live';
  }
  if (liveness === 'WRITER_PRESENT_NOT_MATCHED') {
    return 'qosMismatch';
  }
  if ((health?.samples ?? 0) > 0 || health?.ageMs !== undefined) {
    return 'stale';
  }
  if ((health?.writers ?? 0) > 0 || (health?.discoveredWriters ?? 0) > 0) {
    return 'awaiting';
  }
  return 'notProvided';
}

function makeRow(
  id: string,
  configured: boolean,
  unsupportedByConfig: boolean,
  health: HealthTopicRow | undefined,
): DataSourceRow {
  return {
    id,
    configured,
    status: classify(unsupportedByConfig, health),
    ageMs: health?.ageMs ?? null,
  };
}

// Outer join by topic id: configured topics keep config order (even when never
// seen), then discovered-but-unconfigured topics from health follow.
export function joinDataSources(
  configTopics: readonly ConfigTopicRow[] | undefined,
  healthTopics: readonly HealthTopicRow[] | undefined,
): DataSourceRow[] {
  const healthById = new Map<string, HealthTopicRow>();
  for (const row of healthTopics ?? []) {
    healthById.set(row.id, row);
  }
  const rows: DataSourceRow[] = [];
  const joined = new Set<string>();
  for (const topic of configTopics ?? []) {
    joined.add(topic.id);
    rows.push(makeRow(topic.id, topic.configured, !topic.supported, healthById.get(topic.id)));
  }
  for (const row of healthTopics ?? []) {
    if (!joined.has(row.id)) {
      rows.push(makeRow(row.id, row.configured ?? false, false, row));
    }
  }
  return rows;
}

// The wire's own health.fresh/health.total span every discovered topic, which
// against a full autonomy stack reads far healthier than the truth. Count only
// what Aegis is configured to read.
export function summarizeDataSources(rows: readonly DataSourceRow[]): DataSourceSummary {
  let fresh = 0;
  let total = 0;
  let notProvided = 0;
  let others = 0;
  for (const row of rows) {
    if (!row.configured) {
      others += 1;
      continue;
    }
    // A topic with no writer and no sample is absent, not failing. A topic that
    // once delivered and stopped classifies as 'stale' and IS counted, so a
    // vehicle going away still shows red.
    if (row.status === 'notProvided' || row.status === 'unsupported') {
      notProvided += 1;
      continue;
    }
    total += 1;
    if (row.status === 'live') {
      fresh += 1;
    }
  }
  return { fresh, total, notProvided, others };
}
