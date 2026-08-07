import type { StoreApi } from 'zustand';

import type { StoreState } from '@/store';
import { useStore } from '@/store';
import type { ConsoleMode } from '@/store/uiSlice';
import { breadcrumbs } from '@/telemetry/breadcrumb';
import type { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';
import { isLinkPending, reduceConnection } from '@/transport/ConnectionMachine';
import type { ConnEffect, ConnEventType, ConnState } from '@/transport/ConnectionMachine';
import type { DataSource, TransportNotice } from '@/transport/DataSource';
import { ReplayDataSource } from '@/transport/ReplayDataSource';
import { SseDataSource } from '@/transport/SseDataSource';
import { historyChannelValues, parseHello } from '@/transport/wire';
import type { HelloRaw, ParsedHello } from '@/transport/wire';

const VEHICLE_POLL_MS = 5000;
const MIN_WATCHDOG_MS = 3000;
const WATCHDOG_TICKS = 5;
const MIN_LINK_TIMEOUT_MS = 15000;
const LINK_TIMEOUT_HEARTBEATS = 2;

export interface TransportControllerDeps {
  source: DataSource;
  replaySource?: DataSource;
  bus: TelemetryBus;
  store: StoreApi<StoreState>;
  crumbs?: BreadcrumbAccumulator;
}

export class TransportController {
  private readonly liveSource: DataSource;
  private readonly replaySource: DataSource;
  private readonly bus: TelemetryBus;
  private readonly store: StoreApi<StoreState>;
  private readonly crumbs: BreadcrumbAccumulator;

  private activeSource: DataSource;
  private connState: ConnState = 'idle';
  private hello: ParsedHello | null = null;
  private watchdogId: number | null = null;
  private linkTimerId: number | null = null;
  // Tracked here rather than in the store: ticks arrive at 20 Hz and a store
  // write per tick would re-render the whole console.
  private lastContactMs: number | null = null;
  private pollId: number | null = null;
  private readonly sourceUnsubscribers: (() => void)[] = [];
  private started = false;

  constructor(deps: TransportControllerDeps) {
    this.liveSource = deps.source;
    this.replaySource = deps.replaySource ?? new ReplayDataSource();
    this.activeSource = this.liveSource;
    this.bus = deps.bus;
    this.store = deps.store;
    this.crumbs = deps.crumbs ?? breadcrumbs;
  }

  start(): void {
    if (this.started) {
      return;
    }
    this.started = true;
    const mode = this.store.getState().mode;
    this.activeSource = mode === 'replay' ? this.replaySource : this.liveSource;
    this.attachActiveSource();
    void this.refreshConfig();
    void this.refreshVehicles();
    if (mode === 'replay') {
      this.connectReplay();
    } else {
      this.startVehiclePoll();
      const selectedId = this.store.getState().selectedVehicleId;
      if (selectedId !== null) {
        this.selectVehicle(selectedId);
      }
    }
  }

  stop(): void {
    if (!this.started) {
      return;
    }
    this.dispatch('DISCONNECT');
    this.stopVehiclePoll();
    this.detachActiveSource();
    this.started = false;
  }

  setMode(mode: ConsoleMode): void {
    const state = this.store.getState();
    if (state.mode === mode) {
      return;
    }
    state.setMode(mode);
    if (!this.started) {
      return;
    }
    this.dispatch('DISCONNECT');
    this.stopVehiclePoll();
    this.detachActiveSource();
    this.activeSource = mode === 'replay' ? this.replaySource : this.liveSource;
    this.attachActiveSource();
    if (mode === 'replay') {
      this.connectReplay();
    } else {
      void this.refreshConfig();
      void this.refreshVehicles();
      this.startVehiclePoll();
      const selectedId = this.store.getState().selectedVehicleId;
      if (selectedId !== null) {
        this.selectVehicle(selectedId);
      }
    }
  }

  selectVehicle(id: string): void {
    this.dispatch('DISCONNECT');
    this.store.getState().setSelectedVehicleId(id);
    this.dispatch('CONNECT');
    this.activeSource.connect(id);
  }

  private connectReplay(): void {
    this.dispatch('CONNECT');
    this.activeSource.connect(this.store.getState().selectedVehicleId ?? '');
  }

  private attachActiveSource(): void {
    const source = this.activeSource;
    this.sourceUnsubscribers.push(
      source.on('open', () => {
        this.dispatch('ES_OPEN');
      }),
      source.on('hello', (raw) => {
        this.onHello(raw as HelloRaw);
      }),
      source.on('tick', (tick) => {
        this.bus.pushTick(tick);
        this.crumbs.push(this.bus.latestPose.lat, this.bus.latestPose.lon, tick.t);
        this.lastContactMs = Date.now();
        this.resetWatchdog();
        this.dispatch('TICK');
      }),
      source.on('state', (doc) => {
        this.store.getState().applyStateEvent(doc);
      }),
      source.on('health', (event) => {
        this.store.getState().setHealth(event.health);
      }),
      source.on('error', () => {
        this.clearWatchdog();
        this.dispatch('ES_ERROR');
      }),
      source.on('transport', (notice) => {
        this.onTransportNotice(notice);
      }),
    );
  }

  private detachActiveSource(): void {
    for (const unsubscribe of this.sourceUnsubscribers) {
      unsubscribe();
    }
    this.sourceUnsubscribers.length = 0;
  }

  private startVehiclePoll(): void {
    if (this.pollId !== null) {
      return;
    }
    this.pollId = window.setInterval(() => {
      void this.refreshVehicles();
    }, VEHICLE_POLL_MS);
  }

  private stopVehiclePoll(): void {
    if (this.pollId !== null) {
      window.clearInterval(this.pollId);
      this.pollId = null;
    }
  }

  private onTransportNotice(notice: TransportNotice): void {
    if (notice.type === 'noRecordings') {
      this.store.getState().setReplayAvailable(false);
    }
  }

  private dispatch(event: ConnEventType): void {
    const { state, effects } = reduceConnection(this.connState, event);
    if (state !== this.connState) {
      this.connState = state;
      this.store.getState().setConnState(state);
      this.onStateEntered(state);
    }
    for (const effect of effects) {
      this.runEffect(effect);
    }
  }

  private onStateEntered(state: ConnState): void {
    if (state === 'offline') {
      this.clearLinkTimer();
      this.store.getState().setLinkDown(Date.now(), this.lastContactMs);
      return;
    }
    this.store.getState().clearLinkDown();
    if (isLinkPending(state)) {
      this.startLinkTimer();
    } else {
      this.clearLinkTimer();
    }
  }

  private runEffect(effect: ConnEffect): void {
    if (effect.type === 'resync') {
      void this.resync();
    } else {
      this.clearWatchdog();
      this.clearLinkTimer();
      this.activeSource.disconnect();
      this.bus.clear();
      this.crumbs.clear();
      this.hello = null;
      this.lastContactMs = null;
      const state = this.store.getState();
      state.clearSession();
      state.clearMission();
      state.setSelectedZone(null);
    }
  }

  private onHello(raw: HelloRaw): void {
    const hello = parseHello(raw);
    const previousSessionId = this.hello?.sessionId;
    const previousStartMs = this.store.getState().sessionStartMs;
    const sessionStartMs =
      previousSessionId === hello.sessionId && previousStartMs !== null
        ? previousStartMs
        : hello.tMs;
    this.hello = hello;
    this.bus.bind(hello.poseIndex, hello.channelOrder);
    this.store.getState().setHello(hello, hello.tMs - Date.now(), sessionStartMs);
    if (previousSessionId !== hello.sessionId) {
      void this.refreshConfig();
      void this.refreshVehicles();
    }
    this.resetWatchdog();
    this.dispatch('HELLO');
  }

  private async resync(): Promise<void> {
    const vehicleId = this.store.getState().selectedVehicleId;
    if (vehicleId === null) {
      return;
    }
    try {
      const snapshot = await this.activeSource.fetchSnapshot(vehicleId);
      this.bus.seedPose(snapshot.pose);
      if (snapshot.pose != null) {
        this.crumbs.push(
          snapshot.pose.lat ?? null,
          snapshot.pose.lon ?? null,
          snapshot.tMs ?? snapshot.serverMs ?? Date.now(),
        );
      }
      if (snapshot.health !== undefined) {
        this.store.getState().setHealth(snapshot.health);
      }
      this.store.getState().applySnapshotState(
        {
          objective: snapshot.objective ?? null,
          objectives: snapshot.objectives ?? [],
          features: snapshot.features ?? [],
          payloads: snapshot.payloads ?? [],
        },
        snapshot.stateSeq ?? null,
      );
    } catch {
      // Snapshot refetch retries on the next hello; the live stream keeps flowing regardless.
    }
    try {
      const ids = this.hello?.channelOrder ?? [];
      const history =
        ids.length === 0
          ? null
          : await this.activeSource.fetchHistory(vehicleId, { ids, points: 600, agg: 'minmax' });
      if (history !== null) {
        for (const channel of history.channels) {
          this.bus.seedChannel(channel.id, channel.t, historyChannelValues(channel));
        }
      }
    } catch {
      // A 404 surfaces as null (ignored); other failures retry on the next hello resync.
    }
  }

  private async refreshConfig(): Promise<void> {
    try {
      this.store.getState().setConfig(await this.activeSource.fetchConfig());
    } catch {
      // Retried on the next hello; boot without config keeps defaults.
    }
  }

  private async refreshVehicles(): Promise<void> {
    try {
      const doc = await this.activeSource.fetchVehicles();
      const state = this.store.getState();
      state.setVehicles(doc.vehicles);
      if (state.selectedVehicleId === null) {
        const active = doc.vehicles.find((v) => v.status === 'ACTIVE');
        if (active !== undefined) {
          this.selectVehicle(active.id);
        }
      }
    } catch {
      // Poll retries every VEHICLE_POLL_MS.
    }
  }

  private watchdogTimeoutMs(): number {
    const tickHz = this.hello?.tickHz ?? 0;
    if (tickHz <= 0) {
      return MIN_WATCHDOG_MS;
    }
    return Math.max(MIN_WATCHDOG_MS, (WATCHDOG_TICKS * 1000) / tickHz);
  }

  private resetWatchdog(): void {
    this.clearWatchdog();
    this.watchdogId = window.setTimeout(() => {
      this.watchdogId = null;
      this.dispatch('WATCHDOG_TIMEOUT');
    }, this.watchdogTimeoutMs());
  }

  private clearWatchdog(): void {
    if (this.watchdogId !== null) {
      window.clearTimeout(this.watchdogId);
      this.watchdogId = null;
    }
  }

  private linkTimeoutMs(): number {
    const heartbeatMs = this.hello?.heartbeatMs ?? 0;
    return Math.max(MIN_LINK_TIMEOUT_MS, LINK_TIMEOUT_HEARTBEATS * heartbeatMs);
  }

  // Deliberately not restarted while already pending: the clock runs from the
  // moment data stopped, not from each hop between reconnect states.
  private startLinkTimer(): void {
    if (this.linkTimerId !== null) {
      return;
    }
    this.linkTimerId = window.setTimeout(() => {
      this.linkTimerId = null;
      this.dispatch('LINK_TIMEOUT');
    }, this.linkTimeoutMs());
  }

  private clearLinkTimer(): void {
    if (this.linkTimerId !== null) {
      window.clearTimeout(this.linkTimerId);
      this.linkTimerId = null;
    }
  }
}

let controller: TransportController | null = null;

export function getTransportController(): TransportController {
  controller ??= new TransportController({
    source: new SseDataSource(),
    replaySource: new ReplayDataSource(),
    bus: telemetryBus,
    store: useStore,
  });
  return controller;
}
