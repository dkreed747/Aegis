export interface MockLayerSpec {
  id: string;
  type: string;
  source?: string;
  layout?: Record<string, unknown>;
  paint?: Record<string, unknown>;
}

export interface MockMapOptions {
  container: HTMLElement;
  style: { version: number; sources: Record<string, unknown>; layers: MockLayerSpec[] };
  center?: [number, number];
  zoom?: number;
  dragRotate?: boolean;
  pitchWithRotate?: boolean;
  touchPitch?: boolean;
  rollEnabled?: boolean;
  maxPitch?: number;
  [key: string]: unknown;
}

export class MockGeoJSONSource {
  spec: unknown;
  data: unknown = null;
  setDataCalls = 0;

  constructor(spec: unknown) {
    this.spec = spec;
  }

  setData(data: unknown): void {
    this.data = data;
    this.setDataCalls += 1;
  }
}

const PX_PER_DEG = 2;

export class MockMap {
  static instances: MockMap[] = [];

  readonly options: MockMapOptions;
  readonly sources = new Map<string, MockGeoJSONSource>();
  readonly layers: MockLayerSpec[] = [];
  readonly paintCalls: [string, string, unknown][] = [];
  readonly fitBoundsCalls: [unknown, unknown][] = [];
  readonly handlers = new Map<string, Set<(event: unknown) => void>>();
  keyboardRotationDisabled = false;
  touchRotationDisabled = false;
  removed = false;
  zoom: number;

  readonly keyboard = {
    disableRotation: (): void => {
      this.keyboardRotationDisabled = true;
    },
  };

  readonly touchZoomRotate = {
    disableRotation: (): void => {
      this.touchRotationDisabled = true;
    },
  };

  constructor(options: MockMapOptions) {
    this.options = options;
    this.zoom = options.zoom ?? 1;
    MockMap.instances.push(this);
  }

  isStyleLoaded(): boolean {
    return true;
  }

  on(type: string, handler: (event: unknown) => void): this {
    let set = this.handlers.get(type);
    if (set === undefined) {
      set = new Set();
      this.handlers.set(type, set);
    }
    set.add(handler);
    return this;
  }

  off(type: string, handler: (event: unknown) => void): this {
    this.handlers.get(type)?.delete(handler);
    return this;
  }

  once(type: string, handler: (event: unknown) => void): this {
    const wrapped = (event: unknown): void => {
      this.off(type, wrapped);
      handler(event);
    };
    return this.on(type, wrapped);
  }

  fire(type: string, event: unknown = {}): void {
    for (const handler of [...(this.handlers.get(type) ?? [])]) {
      handler(event);
    }
  }

  addSource(id: string, spec: unknown): void {
    this.sources.set(id, new MockGeoJSONSource(spec));
  }

  removeSource(id: string): void {
    this.sources.delete(id);
  }

  getSource(id: string): MockGeoJSONSource | undefined {
    return this.sources.get(id);
  }

  addLayer(layer: MockLayerSpec, beforeId?: string): void {
    const index = beforeId === undefined ? -1 : this.layers.findIndex((l) => l.id === beforeId);
    if (index === -1) {
      this.layers.push(layer);
    } else {
      this.layers.splice(index, 0, layer);
    }
  }

  removeLayer(id: string): void {
    const index = this.layers.findIndex((layer) => layer.id === id);
    if (index !== -1) {
      this.layers.splice(index, 1);
    }
  }

  getLayer(id: string): MockLayerSpec | undefined {
    return this.layers.find((layer) => layer.id === id);
  }

  setPaintProperty(layerId: string, prop: string, value: unknown): void {
    this.paintCalls.push([layerId, prop, value]);
  }

  project(lngLat: [number, number]): { x: number; y: number } {
    return { x: (lngLat[0] + 180) * PX_PER_DEG, y: (90 - lngLat[1]) * PX_PER_DEG };
  }

  unproject(point: [number, number]): { lng: number; lat: number } {
    return { lng: point[0] / PX_PER_DEG - 180, lat: 90 - point[1] / PX_PER_DEG };
  }

  fitBounds(bounds: unknown, options: unknown): this {
    this.fitBoundsCalls.push([bounds, options]);
    return this;
  }

  getBounds(): { getWest(): number; getSouth(): number; getEast(): number; getNorth(): number } {
    const center = this.getCenter();
    return {
      getWest: () => center.lng - 0.01,
      getSouth: () => center.lat - 0.01,
      getEast: () => center.lng + 0.01,
      getNorth: () => center.lat + 0.01,
    };
  }

  getCenter(): { lng: number; lat: number } {
    const center = this.options.center ?? [0, 0];
    return { lng: center[0], lat: center[1] };
  }

  getZoom(): number {
    return this.zoom;
  }

  getContainer(): HTMLElement {
    return this.options.container;
  }

  resize(): this {
    return this;
  }

  triggerRepaint(): void {}

  remove(): void {
    this.removed = true;
  }
}

export { MockMap as Map };
