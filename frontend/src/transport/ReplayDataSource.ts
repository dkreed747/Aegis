import { Emitter } from '@/lib/emitter';
import type { DataSource, DataSourceEventName, DataSourceEvents } from '@/transport/DataSource';
import type { ConfigDoc, HistoryDoc, SnapshotDoc, VehiclesDoc } from '@/transport/wire';

// TODO(aegis-#4): real replay lands with the recording pipeline; this stub keeps the DataSource seam.
export class ReplayDataSource implements DataSource {
  readonly kind = 'replay' as const;

  private readonly emitter = new Emitter<DataSourceEvents>();

  connect(): void {
    this.emitter.emit('transport', { type: 'noRecordings' });
  }

  disconnect(): void {}

  on<K extends DataSourceEventName>(
    event: K,
    handler: (payload: DataSourceEvents[K]) => void,
  ): () => void {
    return this.emitter.on(event, handler);
  }

  fetchConfig(): Promise<ConfigDoc> {
    return Promise.resolve({
      v: 1,
      capabilities: { live: false, replay: false, tickHz: 0, heartbeatMs: 0, maxSessions: 0 },
      channels: [],
    });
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
