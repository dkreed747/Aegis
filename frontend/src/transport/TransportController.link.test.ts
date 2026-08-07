import { Emitter } from '@/lib/emitter';
import { useStore } from '@/store';
import { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { TelemetryBus } from '@/telemetry/TelemetryBus';
import type { DataSource, DataSourceEventName, DataSourceEvents } from '@/transport/DataSource';
import { TransportController } from '@/transport/TransportController';
import type {
  ConfigDoc,
  HelloRaw,
  HistoryDoc,
  SnapshotDoc,
  TickEvent,
  VehiclesDoc,
} from '@/transport/wire';

function tick(seq: number): TickEvent {
  return { v: 1, t: Date.now(), seq, p: [], c: [] };
}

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

// heartbeatMs 10000 -> link timeout max(15000, 2 * 10000) = 20000.
const LINK_TIMEOUT_MS = 20000;
// tickHz 10 -> watchdog max(3000, 5 * 1000 / 10) = 3000.
const WATCHDOG_MS = 3000;

class FakeLiveSource implements DataSource {
  readonly kind = 'live' as const;
  readonly emitter = new Emitter<DataSourceEvents>();
  disconnectCount = 0;

  connect(): void {}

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
    return Promise.resolve({ v: 1, vehicle: { id: vehicleId, name: 'Ranger' }, pose: null });
  }

  fetchHistory(): Promise<HistoryDoc | null> {
    return Promise.resolve(null);
  }
}

describe('TransportController link supervision', () => {
  let live: FakeLiveSource;
  let controller: TransportController;

  beforeEach(() => {
    vi.useFakeTimers();
    vi.setSystemTime(new Date('2026-08-07T12:00:00Z'));
    live = new FakeLiveSource();
    controller = new TransportController({
      source: live,
      bus: new TelemetryBus(),
      store: useStore,
      crumbs: new BreadcrumbAccumulator(),
    });
    useStore.setState({
      mode: 'live',
      connState: 'idle',
      hello: null,
      offlineSinceMs: null,
      lastContactMs: null,
      selectedVehicleId: 'veh-1',
      vehicles: [],
    });
    controller.start();
  });

  afterEach(() => {
    controller.stop();
    vi.useRealTimers();
  });

  it('escalates a silently hung stream to offline rather than sitting on STALLED', async () => {
    // GIVEN: a live stream that has delivered one tick, then stops without any
    // socket error — the shape an out-of-range robot actually produces
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    live.emitter.emit('tick', tick(1));
    const contactMs = Date.now();
    expect(useStore.getState().connState).toBe('live');

    // WHEN: the watchdog expires, then the link timeout expires on top of it
    await vi.advanceTimersByTimeAsync(WATCHDOG_MS + 1);
    expect(useStore.getState().connState).toBe('stalled');
    await vi.advanceTimersByTimeAsync(LINK_TIMEOUT_MS + 1);

    // THEN: the console declares the link down and records both timestamps
    const state = useStore.getState();
    expect(state.connState).toBe('offline');
    expect(state.offlineSinceMs).toBe(contactMs + WATCHDOG_MS + LINK_TIMEOUT_MS);
    expect(state.lastContactMs).toBe(contactMs);
  });

  it('does not restart the countdown while hopping between pending states', async () => {
    // GIVEN: a stream that stalls and then errors partway through the countdown
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    live.emitter.emit('tick', tick(1));
    await vi.advanceTimersByTimeAsync(WATCHDOG_MS + 1);
    await vi.advanceTimersByTimeAsync(LINK_TIMEOUT_MS - 1000);
    live.emitter.emit('error', undefined);
    expect(useStore.getState().connState).toBe('reconnecting');

    // WHEN: the remainder of the original countdown elapses
    await vi.advanceTimersByTimeAsync(1100);

    // THEN: it goes offline on the original schedule, not a fresh one — the
    // clock runs from when data stopped
    expect(useStore.getState().connState).toBe('offline');
  });

  it('recovers to live and clears the outage markers when the stream returns', async () => {
    // GIVEN: a connection that has gone offline
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    live.emitter.emit('tick', tick(1));
    await vi.advanceTimersByTimeAsync(WATCHDOG_MS + LINK_TIMEOUT_MS + 2);
    expect(useStore.getState().connState).toBe('offline');

    // WHEN: the server comes back and sends its hello
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);
    await vi.advanceTimersByTimeAsync(0);

    // THEN: the console is live again with no residual outage state
    const state = useStore.getState();
    expect(state.connState).toBe('live');
    expect(state.offlineSinceMs).toBeNull();
  });

  it('never declares the link down while ticks keep arriving', async () => {
    // GIVEN: a live stream
    live.emitter.emit('open', undefined);
    live.emitter.emit('hello', HELLO);

    // WHEN: ticks keep arriving well past the link timeout
    for (let i = 0; i < 30; i += 1) {
      live.emitter.emit('tick', tick(i));
      await vi.advanceTimersByTimeAsync(1000);
    }

    // THEN: it stayed live throughout
    expect(useStore.getState().connState).toBe('live');
    expect(useStore.getState().offlineSinceMs).toBeNull();
  });
});
