import type { ConfigTopicRow, HealthTopicRow } from '@/transport/wire';

export interface DataSourceRow {
  id: string;
  configured: boolean;
  live: boolean;
  neverSeen: boolean;
  unsupported: boolean;
  stale: boolean;
  ageMs: number | null;
}

function makeRow(
  id: string,
  configured: boolean,
  unsupportedByConfig: boolean,
  health: HealthTopicRow | undefined,
): DataSourceRow {
  const liveness = health?.liveness;
  return {
    id,
    configured,
    live: liveness === 'LIVE',
    neverSeen: health === undefined || liveness === 'NEVER_SEEN' || health.ageMs === undefined,
    unsupported: unsupportedByConfig || liveness === 'UNSUPPORTED_TYPE',
    stale: health?.stale ?? true,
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
