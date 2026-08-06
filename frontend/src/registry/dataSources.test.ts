import { joinDataSources } from '@/registry/dataSources';
import type { ConfigTopicRow, HealthTopicRow } from '@/transport/wire';

function configTopic(id: string, overrides: Partial<ConfigTopicRow> = {}): ConfigTopicRow {
  return {
    id,
    topic: `UMAA::${id}Type`,
    type: `${id}Type`,
    staleAfterS: 0.5,
    lateJoin: false,
    configured: true,
    supported: true,
    ...overrides,
  };
}

describe('joinDataSources', () => {
  it('marks configured-but-never-seen topics as never seen with no age', () => {
    // GIVEN: a configured topic with no health row at all
    const rows = joinDataSources([configTopic('GlobalPose')], []);

    // THEN: the row appears, not live, never seen, without an age
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({
      id: 'GlobalPose',
      configured: true,
      live: false,
      neverSeen: true,
      ageMs: null,
    });
  });

  it('treats NEVER_SEEN health rows the same as missing ones', () => {
    // GIVEN: a configured topic whose health row reports NEVER_SEEN
    const health: HealthTopicRow[] = [{ id: 'Speed', liveness: 'NEVER_SEEN', stale: true }];

    // WHEN: joined
    const rows = joinDataSources([configTopic('Speed')], health);

    // THEN: the row is never-seen and red (not live)
    expect(rows[0]).toMatchObject({ neverSeen: true, live: false });
  });

  it('flags unsupported topics so the popover shows not decoded', () => {
    // GIVEN: an unsupported configured topic and an UNSUPPORTED_TYPE health row
    const health: HealthTopicRow[] = [
      { id: 'ObjectiveExecution', liveness: 'UNSUPPORTED_TYPE', stale: true },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('ObjectiveExecution', { supported: false })], health);

    // THEN: the row is unsupported
    expect(rows[0]).toMatchObject({ id: 'ObjectiveExecution', unsupported: true });
  });

  it('appends unconfigured discovered topics after the configured set', () => {
    // GIVEN: one configured topic and one discovered-only health row
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
      { id: 'MysteryTopic', configured: false, liveness: 'LIVE', stale: false, ageMs: 12 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('GlobalPose')], health);

    // THEN: the discovered topic trails the configured one, marked unconfigured
    expect(rows.map((r) => r.id)).toEqual(['GlobalPose', 'MysteryTopic']);
    expect(rows[1]).toMatchObject({ configured: false, live: true, ageMs: 12 });
  });

  it('carries liveness and age through for live topics', () => {
    // GIVEN: a live health row with a fresh sample
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('GlobalPose')], health);

    // THEN: the row is live with the sampled age
    expect(rows[0]).toMatchObject({ live: true, neverSeen: false, stale: false, ageMs: 40 });
  });
});
