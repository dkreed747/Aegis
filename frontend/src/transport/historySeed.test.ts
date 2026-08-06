import { Emitter } from '@/lib/emitter';
import { useStore } from '@/store';
import { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { TelemetryBus } from '@/telemetry/TelemetryBus';
import type { DataSource, DataSourceEventName, DataSourceEvents } from '@/transport/DataSource';
import { TransportController } from '@/transport/TransportController';
import { historyChannelValues } from '@/transport/wire';
import type {
  ConfigDoc,
  HelloRaw,
  HistoryDoc,
  HistoryQuery,
  SnapshotDoc,
  VehiclesDoc,
} from '@/transport/wire';

const HELLO: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000000,
  snapshotSeq: 1,
  tickHz: 10,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon'],
  channelOrder: ['roll', 'pitch'],
};

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 10, heartbeatMs: 10000, maxSessions: 4 },
  channels: [],
};

class FakeDataSource implements DataSource {
  readonly kind = 'live' as const;
  readonly emitter = new Emitter<DataSourceEvents>();
  readonly historyCalls: [string, HistoryQuery][] = [];
  historyResult: HistoryDoc | null = null;

  connect(): void {}

  disconnect(): void {}

  on<K extends DataSourceEventName>(
    event: K,
    handler: (payload: DataSourceEvents[K]) => void,
  ): () => void {
    return this.emitter.on(event, handler);
  }

  fetchConfig(): Promise<ConfigDoc> {
    return Promise.resolve(CONFIG);
  }

  fetchVehicles(): Promise<VehiclesDoc> {
    return Promise.resolve({ v: 1, vehicles: [] });
  }

  fetchSnapshot(vehicleId: string): Promise<SnapshotDoc> {
    return Promise.resolve({ v: 1, vehicle: { id: vehicleId, name: 'Test' }, pose: null });
  }

  fetchHistory(vehicleId: string, query: HistoryQuery): Promise<HistoryDoc | null> {
    this.historyCalls.push([vehicleId, query]);
    return Promise.resolve(this.historyResult);
  }
}

async function flushAsync(): Promise<void> {
  await new Promise((resolve) => {
    setTimeout(resolve, 0);
  });
}

describe('historyChannelValues', () => {
  it('maps minmax SoA channels to bucket midpoints', () => {
    // GIVEN: a minmax channel with min/max envelopes
    const channel = { id: 'roll', seq: 3, t: [10, 20, 30], min: [0, -4, 2], max: [10, -2, 2] };

    // WHEN: values are derived
    // THEN: each point is (min+max)/2
    expect(historyChannelValues(channel)).toEqual([5, -3, 2]);
  });

  it('passes raw val series through unchanged', () => {
    // GIVEN: a raw-agg channel keyed val
    const channel = { id: 'roll', seq: 3, t: [10, 20], val: [1.5, null] };

    // WHEN: values are derived
    // THEN: the val array is returned as-is
    expect(historyChannelValues(channel)).toEqual([1.5, null]);
  });

  it('turns incomplete minmax buckets into gaps', () => {
    // GIVEN: envelopes containing nulls and NaN
    const channel = {
      id: 'roll',
      seq: 3,
      t: [10, 20, 30],
      min: [null, 1, Number.NaN],
      max: [4, 3, 5],
    };

    // WHEN: values are derived
    // THEN: unusable buckets become null gaps
    expect(historyChannelValues(channel)).toEqual([null, 2, null]);
  });
});

describe('TransportController history backfill', () => {
  let source: FakeDataSource;
  let bus: TelemetryBus;
  let controller: TransportController;

  beforeEach(() => {
    source = new FakeDataSource();
    bus = new TelemetryBus();
    controller = new TransportController({
      source,
      bus,
      store: useStore,
      crumbs: new BreadcrumbAccumulator(),
    });
    useStore.setState({ selectedVehicleId: null, hello: null, sessionStartMs: null });
    controller.start();
  });

  afterEach(() => {
    controller.stop();
  });

  it('fetches minmax history for all hello channels and seeds rings deduped against live', async () => {
    // GIVEN: a connected vehicle whose history returns midpoint-able buckets around live data
    source.historyResult = {
      channels: [
        { id: 'roll', seq: 1, t: [1000, 2000, 3000], min: [4, 4, 4], max: [6, 6, 6] },
        { id: 'pitch', seq: 1, t: [1500], min: [-2], max: [0] },
      ],
    };
    controller.selectVehicle('veh-1');
    source.emitter.emit('open', undefined);
    source.emitter.emit('hello', HELLO);
    // Live tick lands before the async backfill resolves
    source.emitter.emit('tick', { v: 1, t: 2000, seq: 1, p: null, c: [1, -3] });

    // WHEN: the resync completes
    await flushAsync();
    await flushAsync();

    // THEN: history was requested for every hello channel as 600-point minmax
    expect(source.historyCalls).toHaveLength(1);
    expect(source.historyCalls[0]?.[1]).toEqual({
      ids: ['roll', 'pitch'],
      points: 600,
      agg: 'minmax',
    });

    // THEN: roll keeps only pre-live midpoints (t>=2000 deduped) ahead of the live sample
    const t = new Float64Array(8);
    const v = new Float64Array(8);
    const rollRing = bus.ring('roll');
    expect(rollRing?.snapshotInto(t, v)).toBe(2);
    expect([t[0], v[0]]).toEqual([1000, 5]);
    expect([t[1], v[1]]).toEqual([2000, 1]);

    // THEN: pitch seeds its midpoint behind its live sample
    const pitchRing = bus.ring('pitch');
    expect(pitchRing?.snapshotInto(t, v)).toBe(2);
    expect([t[0], v[0]]).toEqual([1500, -1]);
    expect([t[1], v[1]]).toEqual([2000, -3]);
  });

  it('ignores a 404 (null) history response and leaves rings live-only', async () => {
    // GIVEN: a history endpoint that 404s (surfaced as null)
    source.historyResult = null;
    controller.selectVehicle('veh-1');
    source.emitter.emit('open', undefined);
    source.emitter.emit('hello', HELLO);
    source.emitter.emit('tick', { v: 1, t: 2000, seq: 1, p: null, c: [1, -1] });

    // WHEN: the resync completes
    await flushAsync();
    await flushAsync();

    // THEN: the fetch happened but rings hold only live samples
    expect(source.historyCalls).toHaveLength(1);
    const t = new Float64Array(8);
    const v = new Float64Array(8);
    expect(bus.ring('roll')?.snapshotInto(t, v)).toBe(1);
    expect([t[0], v[0]]).toEqual([2000, 1]);
  });
});
