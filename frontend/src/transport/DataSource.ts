import type {
  ConfigDoc,
  HealthEvent,
  HistoryDoc,
  HistoryQuery,
  SnapshotDoc,
  StateEventDoc,
  TickEvent,
  VehiclesDoc,
} from '@/transport/wire';

export interface TransportNotice {
  type: 'noRecordings';
}

export interface DataSourceEvents extends Record<string, unknown> {
  open: undefined;
  hello: unknown;
  tick: TickEvent;
  state: StateEventDoc;
  health: HealthEvent;
  error: undefined;
  transport: TransportNotice;
}

export type DataSourceEventName = keyof DataSourceEvents & string;

export interface DataSource {
  readonly kind: 'live' | 'replay';
  connect(vehicleId: string): void;
  disconnect(): void;
  on<K extends DataSourceEventName>(
    event: K,
    handler: (payload: DataSourceEvents[K]) => void,
  ): () => void;
  fetchConfig(): Promise<ConfigDoc>;
  fetchVehicles(): Promise<VehiclesDoc>;
  fetchSnapshot(vehicleId: string): Promise<SnapshotDoc>;
  fetchHistory(vehicleId: string, query: HistoryQuery): Promise<HistoryDoc | null>;
}
