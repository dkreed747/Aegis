import { fromArrayBuffer } from 'geotiff';
import type { GeoTIFFImage } from 'geotiff';
import proj4 from 'proj4';

import type {
  GeoTiffFailureReason,
  GeoTiffParseReply,
  GeoTiffParseRequest,
} from '@/components/map/geotiff/geotiffProtocol';
import type { OverlayCorners } from '@/components/map/MapLibreMap';

type Band =
  | Uint8Array
  | Uint8ClampedArray
  | Int8Array
  | Uint16Array
  | Int16Array
  | Uint32Array
  | Int32Array
  | Float32Array
  | Float64Array;

interface WorkerScope {
  onmessage: ((event: MessageEvent<GeoTiffParseRequest>) => void) | null;
  postMessage(message: GeoTiffParseReply, transfer?: Transferable[]): void;
}

const scope = self as unknown as WorkerScope;

const MAX_EDGE_PX = 4096;
const EPSG_WGS84 = 4326;
const EPSG_WEB_MERCATOR = 3857;
const EPSG_USER_DEFINED = 32767;
const COMPRESSION_JPEG2000_A = 33003;
const COMPRESSION_JPEG2000_B = 33005;
const COMPRESSION_JPEG2000_C = 34712;
const COMPRESSION_LERC = 34887;
const UNSUPPORTED_COMPRESSIONS = new Set([
  COMPRESSION_JPEG2000_A,
  COMPRESSION_JPEG2000_B,
  COMPRESSION_JPEG2000_C,
  COMPRESSION_LERC,
]);

class ParseFailure extends Error {
  readonly reason: GeoTiffFailureReason;

  constructor(reason: GeoTiffFailureReason) {
    super(reason);
    this.reason = reason;
  }
}

function classifyError(error: unknown): GeoTiffFailureReason {
  const message = error instanceof Error ? error.message : '';
  return /compression|decoder|decoding/i.test(message) ? 'compression' : 'unreadable';
}

// Built-in defs cover 4326/3857 only; register the common survey CRS families.
function projDefinition(epsg: number): string | null {
  if (epsg === 4269) {
    return '+proj=longlat +datum=NAD83 +no_defs';
  }
  if (epsg === 3395) {
    return '+proj=merc +lon_0=0 +k=1 +x_0=0 +y_0=0 +datum=WGS84 +units=m +no_defs';
  }
  if (epsg >= 32601 && epsg <= 32660) {
    return `+proj=utm +zone=${String(epsg - 32600)} +datum=WGS84 +units=m +no_defs`;
  }
  if (epsg >= 32701 && epsg <= 32760) {
    return `+proj=utm +zone=${String(epsg - 32700)} +south +datum=WGS84 +units=m +no_defs`;
  }
  if (epsg >= 26901 && epsg <= 26923) {
    return `+proj=utm +zone=${String(epsg - 26900)} +datum=NAD83 +units=m +no_defs`;
  }
  return null;
}

function toLonLat(epsg: number, x: number, y: number): [number, number] {
  if (epsg === EPSG_WGS84) {
    return [x, y];
  }
  const definition = epsg === EPSG_WEB_MERCATOR ? 'EPSG:3857' : projDefinition(epsg);
  if (definition === null) {
    throw new ParseFailure('crs');
  }
  try {
    const [lon, lat] = proj4(definition, 'EPSG:4326', [x, y]);
    return [lon, lat];
  } catch {
    throw new ParseFailure('crs');
  }
}

function isByteBand(band: Band): boolean {
  return band instanceof Uint8Array || band instanceof Uint8ClampedArray;
}

function minMaxOf(bands: readonly Band[]): [number, number] {
  let min = Infinity;
  let max = -Infinity;
  for (const band of bands) {
    for (let i = 0; i < band.length; i += 1) {
      const value = band[i] ?? NaN;
      if (Number.isFinite(value)) {
        min = Math.min(min, value);
        max = Math.max(max, value);
      }
    }
  }
  if (!Number.isFinite(min) || max <= min) {
    return [0, 1];
  }
  return [min, max];
}

function stretch(value: number, range: [number, number] | null): number {
  if (range === null) {
    return value;
  }
  return ((value - range[0]) / (range[1] - range[0])) * 255;
}

function rasterToRgba(bands: readonly Band[], pixelCount: number): Uint8ClampedArray<ArrayBuffer> {
  const red = bands[0];
  if (red === undefined) {
    throw new ParseFailure('unreadable');
  }
  const gray = bands.length < 3;
  const green = gray ? red : bands[1];
  const blue = gray ? red : bands[2];
  if (green === undefined || blue === undefined) {
    throw new ParseFailure('unreadable');
  }
  const alpha = bands.length === 2 ? bands[1] : bands.length >= 4 ? bands[3] : undefined;
  const byteColor = isByteBand(red) && isByteBand(green) && isByteBand(blue);
  const colorRange = byteColor ? null : minMaxOf(gray ? [red] : [red, green, blue]);
  const alphaRange = alpha === undefined || isByteBand(alpha) ? null : minMaxOf([alpha]);
  const rgba = new Uint8ClampedArray(new ArrayBuffer(pixelCount * 4));
  for (let i = 0; i < pixelCount; i += 1) {
    const r = red[i] ?? NaN;
    const g = green[i] ?? NaN;
    const b = blue[i] ?? NaN;
    if (!Number.isFinite(r) || !Number.isFinite(g) || !Number.isFinite(b)) {
      continue;
    }
    const offset = i * 4;
    rgba[offset] = stretch(r, colorRange);
    rgba[offset + 1] = stretch(g, colorRange);
    rgba[offset + 2] = stretch(b, colorRange);
    if (alpha === undefined) {
      rgba[offset + 3] = 255;
    } else {
      const a = alpha[i] ?? NaN;
      rgba[offset + 3] = Number.isFinite(a) ? stretch(a, alphaRange) : 0;
    }
  }
  return rgba;
}

function cornerCoordinates(image: GeoTIFFImage, epsg: number): OverlayCorners {
  let bbox: number[];
  try {
    bbox = image.getBoundingBox();
  } catch {
    throw new ParseFailure('crs');
  }
  const [minX, minY, maxX, maxY] = bbox as [number, number, number, number];
  return [
    toLonLat(epsg, minX, maxY),
    toLonLat(epsg, maxX, maxY),
    toLonLat(epsg, maxX, minY),
    toLonLat(epsg, minX, minY),
  ];
}

function epsgOf(image: GeoTIFFImage): number {
  const geoKeys = image.getGeoKeys() as {
    ProjectedCSTypeGeoKey?: number;
    GeographicTypeGeoKey?: number;
  } | null;
  const epsg = geoKeys?.ProjectedCSTypeGeoKey ?? geoKeys?.GeographicTypeGeoKey;
  if (typeof epsg !== 'number' || epsg === EPSG_USER_DEFINED) {
    throw new ParseFailure('crs');
  }
  return epsg;
}

async function parseGeoTiffFile(
  file: File,
): Promise<{ bitmap: ImageBitmap; coordinates: OverlayCorners }> {
  let image: GeoTIFFImage;
  try {
    const tiff = await fromArrayBuffer(await file.arrayBuffer());
    image = await tiff.getImage();
  } catch {
    throw new ParseFailure('unreadable');
  }

  const compression = image.fileDirectory.getValue('Compression');
  if (compression !== undefined && UNSUPPORTED_COMPRESSIONS.has(compression)) {
    throw new ParseFailure('compression');
  }

  const coordinates = cornerCoordinates(image, epsgOf(image));

  const fullWidth = image.getWidth();
  const fullHeight = image.getHeight();
  const scale = Math.min(1, MAX_EDGE_PX / Math.max(fullWidth, fullHeight));
  const width = Math.max(1, Math.round(fullWidth * scale));
  const height = Math.max(1, Math.round(fullHeight * scale));

  let bands: Band[];
  try {
    const rasters = await image.readRasters({ width, height });
    bands = Array.from(rasters as unknown as ArrayLike<Band>);
  } catch (error) {
    throw new ParseFailure(classifyError(error));
  }

  const rgba = rasterToRgba(bands, width * height);
  const bitmap = await createImageBitmap(new ImageData(rgba, width, height));
  return { bitmap, coordinates };
}

async function handleRequest(request: GeoTiffParseRequest): Promise<void> {
  try {
    const { bitmap, coordinates } = await parseGeoTiffFile(request.file);
    scope.postMessage({ id: request.id, ok: true, bitmap, coordinates }, [bitmap]);
  } catch (error) {
    const reason = error instanceof ParseFailure ? error.reason : classifyError(error);
    scope.postMessage({ id: request.id, ok: false, reason });
  }
}

scope.onmessage = (event) => {
  void handleRequest(event.data);
};
