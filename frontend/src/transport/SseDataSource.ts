import { Emitter } from '@/lib/emitter';
import type { DataSource, DataSourceEventName, DataSourceEvents } from '@/transport/DataSource';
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

const API_BASE = '/api/v1';

async function fetchJson<T>(url: string): Promise<T> {
  const res = await fetch(url);
  if (!res.ok) {
    throw new Error(`GET ${url} -> ${String(res.status)}`);
  }
  return (await res.json()) as T;
}

export class SseDataSource implements DataSource {
  readonly kind = 'live' as const;

  private readonly emitter = new Emitter<DataSourceEvents>();
  private source: EventSource | null = null;

  connect(vehicleId: string): void {
    this.disconnect();
    const source = new EventSource(`${API_BASE}/vehicles/${vehicleId}/stream`);
    source.onopen = () => {
      this.emitter.emit('open', undefined);
    };
    source.onerror = () => {
      this.emitter.emit('error', undefined);
    };
    source.addEventListener('hello', (e) => {
      this.emitter.emit('hello', JSON.parse((e as MessageEvent<string>).data) as unknown);
    });
    source.addEventListener('tick', (e) => {
      this.emitter.emit('tick', JSON.parse((e as MessageEvent<string>).data) as TickEvent);
    });
    source.addEventListener('state', (e) => {
      this.emitter.emit('state', JSON.parse((e as MessageEvent<string>).data) as StateEventDoc);
    });
    source.addEventListener('health', (e) => {
      this.emitter.emit('health', JSON.parse((e as MessageEvent<string>).data) as HealthEvent);
    });
    this.source = source;
  }

  disconnect(): void {
    if (this.source !== null) {
      this.source.close();
      this.source = null;
    }
  }

  on<K extends DataSourceEventName>(
    event: K,
    handler: (payload: DataSourceEvents[K]) => void,
  ): () => void {
    return this.emitter.on(event, handler);
  }

  fetchConfig(): Promise<ConfigDoc> {
    return fetchJson<ConfigDoc>(`${API_BASE}/config`);
  }

  fetchVehicles(): Promise<VehiclesDoc> {
    return fetchJson<VehiclesDoc>(`${API_BASE}/vehicles`);
  }

  fetchSnapshot(vehicleId: string): Promise<SnapshotDoc> {
    return fetchJson<SnapshotDoc>(`${API_BASE}/vehicles/${vehicleId}/snapshot`);
  }

  async fetchHistory(vehicleId: string, query: HistoryQuery): Promise<HistoryDoc | null> {
    const params = new URLSearchParams();
    if (query.ids !== undefined && query.ids.length > 0) {
      params.set('ids', query.ids.join(','));
    }
    if (query.fromMs !== undefined) {
      params.set('fromMs', String(query.fromMs));
    }
    if (query.toMs !== undefined) {
      params.set('toMs', String(query.toMs));
    }
    if (query.points !== undefined) {
      params.set('points', String(query.points));
    }
    if (query.agg !== undefined) {
      params.set('agg', query.agg);
    }
    const qs = params.toString();
    const url = `${API_BASE}/vehicles/${vehicleId}/channels/history${qs.length > 0 ? `?${qs}` : ''}`;
    const res = await fetch(url);
    if (res.status === 404) {
      return null;
    }
    if (!res.ok) {
      throw new Error(`GET ${url} -> ${String(res.status)}`);
    }
    return (await res.json()) as HistoryDoc;
  }
}
