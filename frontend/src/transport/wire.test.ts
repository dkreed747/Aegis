import { TelemetryBus } from '@/telemetry/TelemetryBus';
import { parseHello } from '@/transport/wire';
import type { HelloRaw } from '@/transport/wire';

const CHANNEL_ORDER = [
  'roll',
  'pitch',
  'yaw',
  'rollRate',
  'pitchRate',
  'yawRate',
  'sog',
  'stw',
  'depth',
  'altitude',
  'surge',
  'sway',
  'heave',
];

const HELLO_10_SLOT: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000123,
  snapshotSeq: 826,
  tickHz: 20,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon', 'hdgTrue', 'course', 'depth', 'alt', 'roll', 'pitch', 'yaw', 'ageMs'],
  channelOrder: CHANNEL_ORDER,
};

const HELLO_9_SLOT: HelloRaw = {
  v: 1,
  sessionId: 's_2',
  tMs: 1700000000456,
  seq: 913,
  tickHz: 24,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon', 'hdgTrue', 'course', 'depth', 'alt', 'roll', 'pitch', 'ageMs'],
  channelOrder: CHANNEL_ORDER,
};

describe('parseHello', () => {
  it('normalizes a 10-slot hello carrying serverMs and snapshotSeq', () => {
    // GIVEN: the current wire shape (10 pose slots, serverMs/snapshotSeq meta)
    // WHEN: parsed
    const hello = parseHello(HELLO_10_SLOT);

    // THEN: meta is normalized and every slot binds by name
    expect(hello.sessionId).toBe('s_1');
    expect(hello.tMs).toBe(1700000000123);
    expect(hello.seq).toBe(826);
    expect(hello.tickHz).toBe(20);
    expect(hello.poseIndex).toEqual({
      lat: 0,
      lon: 1,
      hdgTrue: 2,
      course: 3,
      depth: 4,
      alt: 5,
      roll: 6,
      pitch: 7,
      yaw: 8,
      ageMs: 9,
    });
    expect(hello.channelOrder).toEqual(CHANNEL_ORDER);
  });

  it('normalizes a 9-slot hello carrying tMs and seq', () => {
    // GIVEN: the post-M3 wire shape (9 pose slots, tMs/seq meta)
    // WHEN: parsed
    const hello = parseHello(HELLO_9_SLOT);

    // THEN: meta is normalized, ageMs moves to slot 8 and yaw disappears
    expect(hello.tMs).toBe(1700000000456);
    expect(hello.seq).toBe(913);
    expect(hello.poseIndex['ageMs']).toBe(8);
    expect('yaw' in hello.poseIndex).toBe(false);
  });

  it('binds pose fields by name so 9- and 10-slot ticks read identically', () => {
    // GIVEN: buses bound from each hello variant
    const bus10 = new TelemetryBus();
    const hello10 = parseHello(HELLO_10_SLOT);
    bus10.bind(hello10.poseIndex, hello10.channelOrder);

    const bus9 = new TelemetryBus();
    const hello9 = parseHello(HELLO_9_SLOT);
    bus9.bind(hello9.poseIndex, hello9.channelOrder);

    // WHEN: equivalent ticks arrive in each slot layout
    bus10.pushTick({
      v: 1,
      t: 1000,
      seq: 1,
      p: [42.218514, -80.065171, 356.6, 354.2, 7.6, 10.4, -0.06, -5.56, 356.6, 100],
    });
    bus9.pushTick({
      v: 1,
      t: 1000,
      seq: 1,
      p: [42.218514, -80.065171, 356.6, 354.2, 7.6, 10.4, -0.06, -5.56, 100],
    });

    // THEN: both buses expose the same named pose
    const expected = {
      lat: 42.218514,
      lon: -80.065171,
      hdgTrue: 356.6,
      course: 354.2,
      depth: 7.6,
      alt: 10.4,
      roll: -0.06,
      pitch: -5.56,
      ageMs: 100,
    };
    expect(bus10.latestPose).toEqual(expected);
    expect(bus9.latestPose).toEqual(expected);
  });

  it('routes in-slot channel values by channelOrder position and keeps nulls as gaps', () => {
    // GIVEN: a bus bound from the 10-slot hello
    const bus = new TelemetryBus();
    const hello = parseHello(HELLO_10_SLOT);
    bus.bind(hello.poseIndex, hello.channelOrder);

    // WHEN: a tick with a c[] array arrives (sog at index 6, stw null)
    const c: (number | null)[] = new Array<number | null>(13).fill(null);
    c[6] = 0.22;
    bus.pushTick({ v: 1, t: 2000, seq: 2, p: null, c });

    // THEN: sog binds by name and the null stays a gap
    expect(bus.latestChannel('sog')).toEqual({ t: 2000, v: 0.22 });
    expect(bus.latestChannel('stw')).toEqual({ t: 2000, v: null });
  });
});
