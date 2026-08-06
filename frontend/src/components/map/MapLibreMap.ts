import { Map as MaplibreGlMap } from 'maplibre-gl';
import type {
  ExpressionSpecification,
  GeoJSONSource,
  MapMouseEvent,
  StyleSpecification,
} from 'maplibre-gl';

import 'maplibre-gl/dist/maplibre-gl.css';

import type { LayerTokens } from '@/theme/themes';
import type { FeatureCollection } from 'geojson';

export interface ScreenPoint {
  x: number;
  y: number;
}

export interface GeoPoint {
  lat: number;
  lon: number;
}

export interface GeoBounds {
  west: number;
  south: number;
  east: number;
  north: number;
}

export interface LinePaint {
  color: string;
  widthPx: number;
}

export interface FitOptions {
  paddingPx?: number;
  maxZoom?: number;
}

export type MapEventName = 'render' | 'move' | 'moveend' | 'zoom' | 'load';

export const EMPTY_FEATURE_COLLECTION: FeatureCollection = {
  type: 'FeatureCollection',
  features: [],
};

const BACKGROUND_LAYER_ID = 'background';
const EARTH_CIRCUMFERENCE_M = 40075016.686;
const WORLD_TILE_PX = 512;
const DEG = Math.PI / 180;

export class MapLibreMap {
  private readonly map: MaplibreGlMap;
  private readonly themers = new Set<(tokens: LayerTokens) => void>();

  constructor(container: HTMLElement, tokens: LayerTokens) {
    const style: StyleSpecification = {
      version: 8,
      sources: {},
      layers: [
        {
          id: BACKGROUND_LAYER_ID,
          type: 'background',
          paint: { 'background-color': tokens.mapBg },
        },
      ],
    };
    this.map = new MaplibreGlMap({
      container,
      style,
      center: [0, 0],
      zoom: 1,
      attributionControl: false,
      dragRotate: false,
      pitchWithRotate: false,
      touchPitch: false,
      rollEnabled: false,
      maxPitch: 0,
      fadeDuration: 0,
    });
    this.map.keyboard.disableRotation();
    this.map.touchZoomRotate.disableRotation();
  }

  onceLoaded(callback: () => void): void {
    if (this.map.isStyleLoaded()) {
      callback();
      return;
    }
    this.map.once('load', callback);
  }

  on(event: MapEventName, handler: () => void): () => void {
    this.map.on(event, handler);
    return () => {
      this.map.off(event, handler);
    };
  }

  onMouseMove(handler: (x: number, y: number) => void): () => void {
    const listener = (event: MapMouseEvent): void => {
      handler(event.point.x, event.point.y);
    };
    this.map.on('mousemove', listener);
    return () => {
      this.map.off('mousemove', listener);
    };
  }

  registerThemer(apply: (tokens: LayerTokens) => void): () => void {
    this.themers.add(apply);
    return () => {
      this.themers.delete(apply);
    };
  }

  applyTheme(tokens: LayerTokens): void {
    this.map.setPaintProperty(BACKGROUND_LAYER_ID, 'background-color', tokens.mapBg);
    for (const apply of this.themers) {
      apply(tokens);
    }
  }

  addGeoJsonSource(id: string): void {
    this.map.addSource(id, { type: 'geojson', data: EMPTY_FEATURE_COLLECTION });
  }

  setGeoJsonData(id: string, data: FeatureCollection): void {
    const source = this.map.getSource<GeoJSONSource>(id);
    // v6 setData is async (worker round-trip); layer updates need no completion handling.
    void source?.setData(data);
  }

  addLineLayer(id: string, sourceId: string, paint: LinePaint): void {
    this.map.addLayer({
      id,
      type: 'line',
      source: sourceId,
      layout: { 'line-cap': 'round', 'line-join': 'round' },
      paint: { 'line-color': paint.color, 'line-width': paint.widthPx },
    });
  }

  // Data-driven layers read color/fillOpacity/lineWidth/dashed from feature properties,
  // so restyling (theme, selection) is a setData away — no paint mutation needed.
  addDataDrivenFillLayer(id: string, sourceId: string): void {
    const color: ExpressionSpecification = ['get', 'color'];
    const opacity: ExpressionSpecification = ['get', 'fillOpacity'];
    this.map.addLayer({
      id,
      type: 'fill',
      source: sourceId,
      filter: ['==', ['geometry-type'], 'Polygon'],
      paint: { 'fill-color': color, 'fill-opacity': opacity },
    });
  }

  addDataDrivenLineLayer(id: string, sourceId: string, dashArray?: number[]): void {
    const color: ExpressionSpecification = ['get', 'color'];
    const width: ExpressionSpecification = ['get', 'lineWidth'];
    const dashed: ExpressionSpecification = [
      '==',
      ['get', 'dashed'],
      dashArray === undefined ? 0 : 1,
    ];
    this.map.addLayer({
      id,
      type: 'line',
      source: sourceId,
      filter: ['all', ['!=', ['geometry-type'], 'Point'], dashed],
      layout: { 'line-cap': dashArray === undefined ? 'round' : 'butt', 'line-join': 'round' },
      paint:
        dashArray === undefined
          ? { 'line-color': color, 'line-width': width }
          : { 'line-color': color, 'line-width': width, 'line-dasharray': dashArray },
    });
  }

  addDataDrivenCircleLayer(id: string, sourceId: string, radiusPx: number): void {
    const color: ExpressionSpecification = ['get', 'color'];
    const width: ExpressionSpecification = ['get', 'lineWidth'];
    this.map.addLayer({
      id,
      type: 'circle',
      source: sourceId,
      filter: ['==', ['geometry-type'], 'Point'],
      paint: {
        'circle-radius': radiusPx,
        'circle-opacity': 0,
        'circle-stroke-color': color,
        'circle-stroke-width': width,
      },
    });
  }

  setLineColor(id: string, color: string): void {
    if (this.map.getLayer(id) !== undefined) {
      this.map.setPaintProperty(id, 'line-color', color);
    }
  }

  project(point: GeoPoint): ScreenPoint {
    const projected = this.map.project([point.lon, point.lat]);
    return { x: projected.x, y: projected.y };
  }

  unproject(x: number, y: number): GeoPoint {
    const geo = this.map.unproject([x, y]);
    return { lat: geo.lat, lon: geo.lng };
  }

  fitBounds(bounds: GeoBounds, options: FitOptions = {}): void {
    this.map.fitBounds(
      [
        [bounds.west, bounds.south],
        [bounds.east, bounds.north],
      ],
      {
        padding: options.paddingPx ?? 0,
        maxZoom: options.maxZoom ?? 16,
        duration: 0,
      },
    );
  }

  getBounds(): GeoBounds {
    const bounds = this.map.getBounds();
    return {
      west: bounds.getWest(),
      south: bounds.getSouth(),
      east: bounds.getEast(),
      north: bounds.getNorth(),
    };
  }

  metersPerPixel(): number {
    const centerLat = this.map.getCenter().lat;
    const worldPx = WORLD_TILE_PX * 2 ** this.map.getZoom();
    return (Math.cos(centerLat * DEG) * EARTH_CIRCUMFERENCE_M) / worldPx;
  }

  sizePx(): { width: number; height: number } {
    const container = this.map.getContainer();
    return { width: container.clientWidth, height: container.clientHeight };
  }

  resize(): void {
    this.map.resize();
  }

  remove(): void {
    this.map.remove();
  }
}
