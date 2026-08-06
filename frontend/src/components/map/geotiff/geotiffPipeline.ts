import { geoTiffFailureToast } from '@/components/map/geotiff/geotiffProtocol';
import type {
  GeoTiffParseReply,
  GeoTiffParseResult,
} from '@/components/map/geotiff/geotiffProtocol';
import type { MapLibreMap } from '@/components/map/MapLibreMap';
import { overlayNameFromFilename } from '@/lib/overlayDrop';

export interface GeoTiffTransport {
  parse(file: File): Promise<GeoTiffParseResult>;
}

class GeoTiffWorkerTransport implements GeoTiffTransport {
  private worker: Worker | null = null;
  private nextRequestId = 1;
  private readonly pending = new Map<number, (result: GeoTiffParseResult) => void>();

  parse(file: File): Promise<GeoTiffParseResult> {
    const worker = this.ensureWorker();
    const id = this.nextRequestId;
    this.nextRequestId += 1;
    return new Promise((resolve) => {
      this.pending.set(id, resolve);
      worker.postMessage({ id, file });
    });
  }

  private ensureWorker(): Worker {
    if (this.worker === null) {
      const worker = new Worker(new URL('./geotiff.worker.ts', import.meta.url), {
        type: 'module',
      });
      worker.onmessage = (event: MessageEvent<GeoTiffParseReply>) => {
        const reply = event.data;
        const resolve = this.pending.get(reply.id);
        this.pending.delete(reply.id);
        resolve?.(
          reply.ok
            ? { ok: true, bitmap: reply.bitmap, coordinates: reply.coordinates }
            : { ok: false, reason: reply.reason },
        );
      };
      worker.onerror = () => {
        this.failAllPending();
      };
      this.worker = worker;
    }
    return this.worker;
  }

  private failAllPending(): void {
    const waiting = [...this.pending.values()];
    this.pending.clear();
    this.worker?.terminate();
    this.worker = null;
    for (const resolve of waiting) {
      resolve({ ok: false, reason: 'unreadable' });
    }
  }
}

export const geoTiffWorkerTransport: GeoTiffTransport = new GeoTiffWorkerTransport();

// Resolves to a failure toast text, or null once the overlay source is attached.
export async function loadGeoTiffOverlay(
  map: MapLibreMap,
  rowId: string,
  file: File,
  beforeId: string,
  transport: GeoTiffTransport,
): Promise<string | null> {
  const result = await transport.parse(file);
  if (!result.ok) {
    return geoTiffFailureToast(overlayNameFromFilename(file.name), result.reason);
  }
  map.addImageOverlay(rowId, result.bitmap, result.coordinates, beforeId);
  return null;
}
