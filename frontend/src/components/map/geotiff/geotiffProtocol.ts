import type { OverlayCorners } from '@/components/map/MapLibreMap';

export type GeoTiffFailureReason = 'compression' | 'crs' | 'unreadable';

export interface GeoTiffParseRequest {
  id: number;
  file: File;
}

export type GeoTiffParseReply =
  | { id: number; ok: true; bitmap: ImageBitmap; coordinates: OverlayCorners }
  | { id: number; ok: false; reason: GeoTiffFailureReason };

export type GeoTiffParseResult =
  | { ok: true; bitmap: ImageBitmap; coordinates: OverlayCorners }
  | { ok: false; reason: GeoTiffFailureReason };

export function geoTiffFailureToast(name: string, reason: GeoTiffFailureReason): string {
  if (reason === 'compression') {
    return `${name}: unsupported GeoTIFF compression`;
  }
  if (reason === 'crs') {
    return `${name}: unsupported coordinate system`;
  }
  return `${name}: not a readable GeoTIFF`;
}
