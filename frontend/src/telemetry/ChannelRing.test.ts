import { ChannelRing } from '@/telemetry/ChannelRing';

describe('ChannelRing', () => {
  it('wraps once capacity is exceeded, dropping the oldest samples', () => {
    // GIVEN: a ring with capacity 4
    const ring = new ChannelRing(4);

    // WHEN: 6 samples are pushed
    for (let i = 1; i <= 6; i += 1) {
      ring.push(i * 10, i);
    }

    // THEN: only the newest 4 remain, oldest first
    const t = new Float64Array(4);
    const v = new Float64Array(4);
    expect(ring.snapshotInto(t, v)).toBe(4);
    expect([...t]).toEqual([30, 40, 50, 60]);
    expect([...v]).toEqual([3, 4, 5, 6]);
  });

  it('stores null pushes as NaN gaps and reports them via latest()', () => {
    // GIVEN: a ring with a value then a gap
    const ring = new ChannelRing(8);
    ring.push(1, 5);
    ring.push(2, null);

    // WHEN: the ring is snapshotted
    const t = new Float64Array(8);
    const v = new Float64Array(8);
    const count = ring.snapshotInto(t, v);

    // THEN: the gap round-trips as NaN and latest() yields a null value
    expect(count).toBe(2);
    expect(v[0]).toBe(5);
    expect(Number.isNaN(v[1])).toBe(true);
    expect(ring.latest()).toEqual({ t: 2, v: null });
  });

  it('returns null from latest() when empty', () => {
    // GIVEN: an empty ring
    const ring = new ChannelRing(4);

    // WHEN: latest is queried
    // THEN: it is null
    expect(ring.latest()).toBeNull();
  });

  it('seeds history behind live data, dropping seed points at or after the first live t', () => {
    // GIVEN: a ring already holding live samples at t=100 and t=200
    const ring = new ChannelRing(8);
    ring.push(100, 1);
    ring.push(200, 2);

    // WHEN: history overlapping the live window is seeded
    ring.seed([50, 100, 150], [9, 8, 7]);

    // THEN: only pre-live history survives, ahead of the untouched live samples
    const t = new Float64Array(8);
    const v = new Float64Array(8);
    expect(ring.snapshotInto(t, v)).toBe(3);
    expect([...t.subarray(0, 3)]).toEqual([50, 100, 200]);
    expect([...v.subarray(0, 3)]).toEqual([9, 1, 2]);
  });

  it('keeps all seed points when the ring is empty', () => {
    // GIVEN: an empty ring
    const ring = new ChannelRing(8);

    // WHEN: history is seeded
    ring.seed([1, 2, 3], [10, null, 30]);

    // THEN: every point lands, gaps included
    const t = new Float64Array(8);
    const v = new Float64Array(8);
    expect(ring.snapshotInto(t, v)).toBe(3);
    expect([...t.subarray(0, 3)]).toEqual([1, 2, 3]);
    expect(v[0]).toBe(10);
    expect(Number.isNaN(v[1] as number)).toBe(true);
    expect(v[2]).toBe(30);
  });

  it('reuses caller buffers across snapshotInto calls without allocating', () => {
    // GIVEN: a ring and one pair of preallocated buffers
    const ring = new ChannelRing(4);
    ring.push(1, 11);
    ring.push(2, 22);
    const t = new Float64Array(4);
    const v = new Float64Array(4);

    // WHEN: snapshotInto runs twice into the same buffers as data grows
    const first = ring.snapshotInto(t, v);
    ring.push(3, 33);
    const second = ring.snapshotInto(t, v);

    // THEN: both calls fill the same buffers with the current window
    expect(first).toBe(2);
    expect(second).toBe(3);
    expect([...t.subarray(0, 3)]).toEqual([1, 2, 3]);
    expect([...v.subarray(0, 3)]).toEqual([11, 22, 33]);
  });

  it('honors undersized output buffers by copying only the newest samples that fit', () => {
    // GIVEN: a ring with 3 samples and buffers sized for 2
    const ring = new ChannelRing(8);
    ring.push(1, 1);
    ring.push(2, 2);
    ring.push(3, 3);
    const t = new Float64Array(2);
    const v = new Float64Array(2);

    // WHEN: snapshotInto runs
    const count = ring.snapshotInto(t, v);

    // THEN: the newest 2 samples are returned
    expect(count).toBe(2);
    expect([...t]).toEqual([2, 3]);
    expect([...v]).toEqual([2, 3]);
  });
});
