import { joinDataSources, summarizeDataSources } from '@/registry/dataSources';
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
  it('reports a topic nobody publishes as not provided rather than as a fault', () => {
    // GIVEN: a configured topic with no health row at all
    // WHEN: joined
    const rows = joinDataSources([configTopic('GlobalPose')], []);

    // THEN: it is notProvided with no age, not an alarm
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({
      id: 'GlobalPose',
      configured: true,
      status: 'notProvided',
      ageMs: null,
    });
  });

  it('separates a silent writer from a topic with no writer at all', () => {
    // GIVEN: two NEVER_SEEN topics, one with a matched writer and one without
    const health: HealthTopicRow[] = [
      { id: 'Speed', liveness: 'NEVER_SEEN', stale: true, writers: 1, samples: 0 },
      { id: 'Depth', liveness: 'NEVER_SEEN', stale: true, writers: 0, samples: 0 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('Speed'), configTopic('Depth')], health);

    // THEN: the matched-but-silent one is awaiting, the unpublished one is notProvided
    expect(rows[0]).toMatchObject({ id: 'Speed', status: 'awaiting' });
    expect(rows[1]).toMatchObject({ id: 'Depth', status: 'notProvided' });
  });

  it('counts a writer seen only by discovery as awaiting, not as absent', () => {
    // GIVEN: a topic whose writer discovery saw but our reader never matched
    const health: HealthTopicRow[] = [
      { id: 'Speed', liveness: 'NEVER_SEEN', stale: true, writers: 0, discoveredWriters: 2 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('Speed')], health);

    // THEN: the row is awaiting rather than notProvided
    expect(rows[0]).toMatchObject({ status: 'awaiting' });
  });

  it('surfaces a QoS mismatch as its own status', () => {
    // GIVEN: a topic whose writer discovery sees but our reader could not match
    const health: HealthTopicRow[] = [
      { id: 'Speed', liveness: 'WRITER_PRESENT_NOT_MATCHED', stale: true, discoveredWriters: 1 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('Speed')], health);

    // THEN: it is distinguishable from every other non-live cause
    expect(rows[0]).toMatchObject({ status: 'qosMismatch' });
  });

  it('treats a topic that produced samples and then stopped as the genuine alarm', () => {
    // GIVEN: a topic with samples behind it that is no longer live
    const health: HealthTopicRow[] = [
      { id: 'Speed', liveness: 'DEAD', stale: true, writers: 1, samples: 4200, ageMs: 30000 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('Speed')], health);

    // THEN: it is stale, carrying the age that says how long ago
    expect(rows[0]).toMatchObject({ status: 'stale', ageMs: 30000 });
  });

  it('flags unsupported topics so the popover shows not decoded', () => {
    // GIVEN: an unsupported configured topic and an UNSUPPORTED_TYPE health row
    const health: HealthTopicRow[] = [
      { id: 'ObjectiveExecution', liveness: 'UNSUPPORTED_TYPE', stale: true },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('ObjectiveExecution', { supported: false })], health);

    // THEN: the row is unsupported
    expect(rows[0]).toMatchObject({ id: 'ObjectiveExecution', status: 'unsupported' });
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
    expect(rows[1]).toMatchObject({ configured: false, status: 'live', ageMs: 12 });
  });

  it('carries liveness and age through for live topics', () => {
    // GIVEN: a live health row with a fresh sample
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
    ];

    // WHEN: joined
    const rows = joinDataSources([configTopic('GlobalPose')], health);

    // THEN: the row is live with the sampled age
    expect(rows[0]).toMatchObject({ status: 'live', ageMs: 40 });
  });
});

describe('summarizeDataSources', () => {
  it('excludes discovered-but-unconfigured topics from the headline ratio', () => {
    // GIVEN: one configured live topic and three unconfigured live ones on the bus
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
      { id: 'Other1', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
      { id: 'Other2', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
      { id: 'Other3', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
    ];

    // WHEN: summarized
    const summary = summarizeDataSources(joinDataSources([configTopic('GlobalPose')], health));

    // THEN: the ratio describes only what Aegis reads; the rest are counted apart
    expect(summary).toEqual({ fresh: 1, total: 1, notProvided: 0, others: 3 });
  });

  it('does not count a configured topic as fresh unless it is live', () => {
    // GIVEN: three configured topics in three different non-live states
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
      { id: 'Speed', liveness: 'NEVER_SEEN', stale: true, writers: 1 },
      { id: 'Depth', liveness: 'DEAD', stale: true, samples: 10, ageMs: 90000 },
    ];

    // WHEN: summarized
    const summary = summarizeDataSources(
      joinDataSources(
        [configTopic('GlobalPose'), configTopic('Speed'), configTopic('Depth')],
        health,
      ),
    );

    // THEN: only the live one is fresh
    expect(summary).toEqual({ fresh: 1, total: 3, notProvided: 0, others: 0 });
  });

  it('does not hold topics this vehicle never publishes against the ratio', () => {
    // GIVEN: the shape a real autopilot produces -- three live SA topics, four
    // topics it simply does not implement, and a crowded bus
    const configured = ['GlobalPose', 'Speed', 'Velocity', 'ObjectiveExecution', 'SASStatus'];
    const health: HealthTopicRow[] = [
      { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 0 },
      { id: 'Speed', liveness: 'LIVE', stale: false, ageMs: 0 },
      { id: 'Velocity', liveness: 'LIVE', stale: false, ageMs: 0 },
      { id: 'ObjectiveExecution', liveness: 'NEVER_SEEN', stale: true },
      { id: 'SASStatus', liveness: 'NEVER_SEEN', stale: true },
      { id: 'LogReport', configured: false, liveness: 'LIVE', stale: false, ageMs: 3 },
    ];

    // WHEN: summarized
    const summary = summarizeDataSources(
      joinDataSources(
        configured.map((id) => configTopic(id)),
        health,
      ),
    );

    // THEN: 3/3, not 3/5. A vehicle that does not implement a topic is not a
    // vehicle that is failing to deliver it, and a permanently red headline
    // indicator on a healthy stack is the defect this whole pass exists to fix.
    expect(summary).toEqual({ fresh: 3, total: 3, notProvided: 2, others: 1 });
  });
});
