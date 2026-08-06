import { Emitter } from '@/lib/emitter';
import { useStore } from '@/store';
import { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { TelemetryBus } from '@/telemetry/TelemetryBus';
import type { DataSource, DataSourceEventName, DataSourceEvents } from '@/transport/DataSource';
import { TransportController } from '@/transport/TransportController';
import type { ConfigDoc, HelloRaw, HistoryDoc, SnapshotDoc, VehiclesDoc } from '@/transport/wire';

const HELLO: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000000,
  snapshotSeq: 1,
  tickHz: 10,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon'],
  channelOrder: ['roll'],
};

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 10, heartbeatMs: 10000, maxSessions: 4 },
  channels: [],
};

class FakeLiveSource implements DataSource {
  readonly kind = 'live' as const;
  readonly emitter = new Emitter<DataSourceEvents>();
  readonly connectCalls: string[] = [];
  readonly snapshotCalls: string[] = [];
  disconnectCount = 0;

  connect(vehicleId: string): void {
    this.connectCalls.push(vehicleId);
  }

  disconnect(): void {
    this.disconnectCount += 1;
  }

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
    return Promise.resolve({
      v: 1,
      vehicles: [{ id: 'veh-1', name: 'Ranger', status: 'ACTIVE' }],
    });
  }

  fetchSnapshot(vehicleId: string): Promise<SnapshotDoc> {
    this.snapshotCalls.push(vehicleId);
    return Promise.resolve({ v: 1, vehicle: { id: vehicleId, name: 'Ranger' }, pose: null });
  }

  fetchHistory(): Promise<HistoryDoc | null> {
    return Promise.resolve(null);
  }
}

class FakeReplaySource implements DataSource {
  readonly kind = 'replay' as const;
  readonly emitter = new Emitter<DataSourceEvents>();
  readonly connectCalls: string[] = [];
  disconnectCount = 0;

  connect(vehicleId: string): void {
    this.connectCalls.push(vehicleId);
    this.emitter.emit('transport', { type: 'noRecordings' });
  }

  disconnect(): void {
    this.disconnectCount += 1;
  }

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
    return Promise.reject(new Error(`no recording for ${vehicleId}`));
  }

  fetchHistory(): Promise<HistoryDoc | null> {
    return Promise.resolve(null);
  }
}

async function flushAsync(): Promise<void> {
  await new Promise((resolve) => {
    setTimeout(resolve, 0);
  });
}

describe('TransportController mode switchover', () => {
  let live: FakeLiveSource;
  let replay: FakeReplaySource;
  let controller: TransportController;

  beforeEach(() => {
    live = new FakeLiveSource();
    replay = new FakeReplaySource();
    controller = new TransportController({
      source: live,
      replaySource: replay,
      bus: new TelemetryBus(),
      store: useStore,
      crumbs: new BreadcrumbAccumulator(),
    });
    useStore.setState({
      mode: 'live',
      playing: false,
      playPct: 0,
      replayAvailable: false,
      connState: 'idle',
      hello: null,
      sessionStartMs: null,
      selectedVehicleId: 'veh-1',
      vehicles: [],
    });
    controller.start();
  });

  afterEach(() => {
    controller.stop();
  });

  it('tears down the live source and connects the replay stub on setMode(replay)', () => {
    // GIVEN: a running live connection for veh-1
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    expect(live.connectCalls).toEqual(['veh-1']);

    // WHEN: the mode switches to replay
    controller.setMode('replay');

    // THEN: the live source was disconnected and the replay stub connected for the same vehicle
    expect(live.disconnectCount).toBeGreaterThanOrEqual(1);
    expect(replay.connectCalls).toEqual(['veh-1']);
    expect(useStore.getState().mode).toBe('replay');

    // THEN: the noRecordings notice landed in the store
    expect(useStore.getState().replayAvailable).toBe(false);

    // THEN: events from the detached live source are ignored
    live.emitter.emit('hello', HELLO);
    expect(useStore.getState().hello).toBeNull();
    expect(useStore.getState().sessionStartMs).toBeNull();
  });

  it('reconnects the live source with the full resync flow on setMode(live)', async () => {
    // GIVEN: the console sitting in replay mode with playback engaged
    controller.setMode('replay');
    useStore.setState({ playing: true });

    // WHEN: the mode switches back to live
    controller.setMode('live');

    // THEN: playback stopped and the live source reconnected the selected vehicle
    expect(useStore.getState().playing).toBe(false);
    expect(replay.disconnectCount).toBeGreaterThanOrEqual(1);
    expect(live.connectCalls).toEqual(['veh-1', 'veh-1']);

    // WHEN: the live stream opens and says hello
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    await flushAsync();

    // THEN: the hello resync refetched the snapshot and restored live session semantics
    expect(live.snapshotCalls).toEqual(['veh-1']);
    expect(useStore.getState().connState).toBe('live');
    expect(useStore.getState().sessionStartMs).toBe(1700000000000);
  });

  it('ignores repeated setMode calls for the current mode', () => {
    // GIVEN: the live connection established at start
    expect(live.connectCalls).toEqual(['veh-1']);

    // WHEN: live mode is requested again
    controller.setMode('live');

    // THEN: no reconnect happened
    expect(live.connectCalls).toEqual(['veh-1']);
    expect(live.disconnectCount).toBe(0);
  });
});
