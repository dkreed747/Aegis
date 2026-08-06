export const GEOTIFF_FILE_RE = /\.(tiff?|geotiff)$/i;

export interface DroppedFileLike {
  name: string;
}

export interface OverlayDropPartition<T extends DroppedFileLike> {
  matched: T[];
  toasts: string[];
}

export function partitionOverlayDrop<T extends DroppedFileLike>(
  files: readonly T[],
): OverlayDropPartition<T> {
  const matched = files.filter((file) => GEOTIFF_FILE_RE.test(file.name));
  const toasts: string[] = [];
  if (matched.length > 0) {
    toasts.push(`Added ${String(matched.length)} overlay${matched.length > 1 ? 's' : ''}`);
  }
  if (files.length > matched.length) {
    toasts.push('Only .tif / .geotiff files can be overlaid');
  }
  return { matched, toasts };
}

export function overlayNameFromFilename(filename: string): string {
  return filename.replace(GEOTIFF_FILE_RE, '');
}

export function droppedTiffSource(filename: string): string {
  return `${filename} · GeoTIFF · dropped`;
}
