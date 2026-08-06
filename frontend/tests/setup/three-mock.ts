// Minimal recording stand-ins for the parts of three.js WorldScene touches.
// Aliased in vite.config.ts test aliases; tests import the Mock* names directly.

export class MockVector3 {
  x: number;
  y: number;
  z: number;

  constructor(x = 0, y = 0, z = 0) {
    this.x = x;
    this.y = y;
    this.z = z;
  }

  set(x: number, y: number, z: number): this {
    this.x = x;
    this.y = y;
    this.z = z;
    return this;
  }

  setScalar(s: number): this {
    return this.set(s, s, s);
  }

  copy(v: { x: number; y: number; z: number }): this {
    return this.set(v.x, v.y, v.z);
  }

  clone(): MockVector3 {
    return new MockVector3(this.x, this.y, this.z);
  }
}

export class MockColor {
  hex = 0;

  constructor(value: number | string = 0) {
    this.set(value);
  }

  set(value: number | string): this {
    this.hex = typeof value === 'string' ? parseInt(value.replace('#', ''), 16) : value;
    return this;
  }

  setHex(hex: number): this {
    this.hex = hex;
    return this;
  }

  getHex(): number {
    return this.hex;
  }
}

export class MockFog {
  constructor(
    public color: number,
    public near: number,
    public far: number,
  ) {}
}

interface MockEuler {
  x: number;
  y: number;
  z: number;
  order: string;
}

export class MockObject3D {
  position = new MockVector3();
  rotation: MockEuler = { x: 0, y: 0, z: 0, order: 'XYZ' };
  scale = new MockVector3(1, 1, 1);
  visible = true;
  children: MockObject3D[] = [];
  parent: MockObject3D | null = null;

  add(...objects: MockObject3D[]): this {
    for (const obj of objects) {
      obj.parent?.remove(obj);
      obj.parent = this;
      this.children.push(obj);
    }
    return this;
  }

  remove(...objects: MockObject3D[]): this {
    for (const obj of objects) {
      const i = this.children.indexOf(obj);
      if (i >= 0) {
        this.children.splice(i, 1);
        obj.parent = null;
      }
    }
    return this;
  }

  clear(): this {
    for (const child of [...this.children]) {
      this.remove(child);
    }
    return this;
  }

  traverse(callback: (obj: MockObject3D) => void): void {
    callback(this);
    for (const child of [...this.children]) {
      child.traverse(callback);
    }
  }
}

export class MockScene extends MockObject3D {
  static instances: MockScene[] = [];

  background: unknown = null;
  fog: unknown = null;

  constructor() {
    super();
    MockScene.instances.push(this);
  }
}

export class MockPerspectiveCamera extends MockObject3D {
  updateProjectionMatrixCalls = 0;

  constructor(
    public fov: number,
    public aspect: number,
    public near: number,
    public far: number,
  ) {
    super();
  }

  updateProjectionMatrix(): void {
    this.updateProjectionMatrixCalls += 1;
  }
}

export class MockHemisphereLight extends MockObject3D {
  constructor(
    public skyColor: number,
    public groundColor: number,
    public intensity: number,
  ) {
    super();
  }
}

export class MockDirectionalLight extends MockObject3D {
  constructor(
    public color: number,
    public intensity: number,
  ) {
    super();
  }
}

export class MockBufferAttribute {
  needsUpdate = false;

  constructor(
    public xs: number[],
    public ys: number[],
    public zs: number[],
  ) {}

  get count(): number {
    return this.xs.length;
  }

  getX(i: number): number {
    return this.xs[i] ?? 0;
  }

  getY(i: number): number {
    return this.ys[i] ?? 0;
  }

  getZ(i: number): number {
    return this.zs[i] ?? 0;
  }

  setY(i: number, v: number): this {
    this.ys[i] = v;
    return this;
  }
}

export class MockBufferGeometry {
  points: { x: number; y: number; z: number }[] = [];
  setFromPointsCalls = 0;
  computeVertexNormalsCalls = 0;
  disposed = false;
  attributes: Record<string, MockBufferAttribute> = {};

  setFromPoints(points: readonly { x: number; y: number; z: number }[]): this {
    this.setFromPointsCalls += 1;
    this.points = points.map((p) => ({ x: p.x, y: p.y, z: p.z }));
    return this;
  }

  getAttribute(name: string): MockBufferAttribute {
    return this.attributes[name] ?? new MockBufferAttribute([], [], []);
  }

  rotateX(angle: number): this {
    const position = this.attributes['position'];
    if (position !== undefined) {
      const cos = Math.cos(angle);
      const sin = Math.sin(angle);
      for (let i = 0; i < position.count; i += 1) {
        const y = position.getY(i);
        const z = position.getZ(i);
        position.ys[i] = y * cos - z * sin;
        position.zs[i] = y * sin + z * cos;
      }
    }
    return this;
  }

  computeVertexNormals(): void {
    this.computeVertexNormalsCalls += 1;
  }

  dispose(): void {
    this.disposed = true;
  }
}

export class MockPlaneGeometry extends MockBufferGeometry {
  constructor(
    public width: number,
    public height: number,
    public widthSegments = 1,
    public heightSegments = 1,
  ) {
    super();
    const xs: number[] = [];
    const ys: number[] = [];
    const zs: number[] = [];
    for (let iy = 0; iy <= this.heightSegments; iy += 1) {
      for (let ix = 0; ix <= this.widthSegments; ix += 1) {
        xs.push(-this.width / 2 + (ix * this.width) / this.widthSegments);
        ys.push(this.height / 2 - (iy * this.height) / this.heightSegments);
        zs.push(0);
      }
    }
    this.attributes['position'] = new MockBufferAttribute(xs, ys, zs);
  }
}

export class MockCylinderGeometry extends MockBufferGeometry {
  constructor(...args: number[]) {
    super();
    this.params = args;
  }

  params: number[];
}

export class MockSphereGeometry extends MockBufferGeometry {
  constructor(...args: number[]) {
    super();
    this.params = args;
  }

  params: number[];
}

export class MockBoxGeometry extends MockBufferGeometry {
  constructor(...args: number[]) {
    super();
    this.params = args;
  }

  params: number[];
}

export class MockTorusGeometry extends MockBufferGeometry {
  constructor(...args: number[]) {
    super();
    this.params = args;
  }

  params: number[];
}

export class MockOctahedronGeometry extends MockBufferGeometry {
  constructor(...args: number[]) {
    super();
    this.params = args;
  }

  params: number[];
}

type MaterialParams = Record<string, unknown>;

export class MockMaterial {
  color = new MockColor(0xffffff);
  transparent = false;
  opacity = 1;
  disposed = false;
  map: MockCanvasTexture | null = null;
  params: MaterialParams;

  constructor(params: MaterialParams = {}) {
    this.params = params;
    for (const [key, value] of Object.entries(params)) {
      if (key === 'color') {
        this.color = new MockColor(value as number | string);
      } else if (key === 'map') {
        this.map = value as MockCanvasTexture;
      } else {
        (this as unknown as Record<string, unknown>)[key] = value;
      }
    }
  }

  dispose(): void {
    this.disposed = true;
  }
}

export class MockMeshBasicMaterial extends MockMaterial {}
export class MockMeshPhongMaterial extends MockMaterial {}
export class MockMeshLambertMaterial extends MockMaterial {}
export class MockLineBasicMaterial extends MockMaterial {}
export class MockLineDashedMaterial extends MockMaterial {}
export class MockSpriteMaterial extends MockMaterial {}

export class MockMesh extends MockObject3D {
  constructor(
    public geometry: MockBufferGeometry,
    public material: MockMaterial,
  ) {
    super();
  }
}

export class MockLine extends MockObject3D {
  computeLineDistancesCalls = 0;

  constructor(
    public geometry: MockBufferGeometry,
    public material: MockMaterial,
  ) {
    super();
  }

  computeLineDistances(): this {
    this.computeLineDistancesCalls += 1;
    return this;
  }
}

export class MockSprite extends MockObject3D {
  constructor(public material: MockMaterial) {
    super();
  }
}

export class MockGridHelper extends MockObject3D {
  static instances: MockGridHelper[] = [];

  geometry = new MockBufferGeometry();
  material: MockMaterial;

  constructor(
    public size: number,
    public divisions: number,
    public color1?: number,
    public color2?: number,
  ) {
    super();
    this.material = new MockMaterial();
    this.material.color = new MockColor(color1 ?? 0x444444);
    MockGridHelper.instances.push(this);
  }
}

export class MockAxesHelper extends MockObject3D {
  geometry = new MockBufferGeometry();
  material = new MockMaterial();

  constructor(public size: number) {
    super();
  }
}

export class MockCanvasTexture {
  static created = 0;
  static instances: MockCanvasTexture[] = [];

  needsUpdate = false;
  minFilter: unknown = null;
  disposed = false;

  constructor(public canvas: HTMLCanvasElement) {
    MockCanvasTexture.created += 1;
    MockCanvasTexture.instances.push(this);
  }

  dispose(): void {
    this.disposed = true;
  }
}

export class MockCatmullRomCurve3 {
  constructor(public points: MockVector3[]) {}

  getPoints(divisions: number): MockVector3[] {
    if (this.points.length === 0) {
      return [];
    }
    const out: MockVector3[] = [];
    for (let i = 0; i <= divisions; i += 1) {
      const t = (i / divisions) * (this.points.length - 1);
      const idx = Math.min(Math.floor(t), this.points.length - 2);
      const frac = t - idx;
      const a = this.points[Math.max(idx, 0)] ?? new MockVector3();
      const b = this.points[Math.min(idx + 1, this.points.length - 1)] ?? a;
      out.push(
        new MockVector3(
          a.x + (b.x - a.x) * frac,
          a.y + (b.y - a.y) * frac,
          a.z + (b.z - a.z) * frac,
        ),
      );
    }
    return out;
  }
}

export class MockWebGLRenderer {
  static instances: MockWebGLRenderer[] = [];

  domElement: HTMLCanvasElement = document.createElement('canvas');
  pixelRatio = 1;
  outputColorSpace: unknown = null;
  toneMapping: unknown = null;
  sizes: [number, number][] = [];
  renderCount = 0;
  disposed = false;
  contextLost = false;

  constructor(public params: MaterialParams = {}) {
    MockWebGLRenderer.instances.push(this);
  }

  setPixelRatio(ratio: number): void {
    this.pixelRatio = ratio;
  }

  setSize(width: number, height: number): void {
    this.sizes.push([width, height]);
  }

  render(): void {
    this.renderCount += 1;
  }

  dispose(): void {
    this.disposed = true;
  }

  forceContextLoss(): void {
    this.contextLost = true;
  }
}

export function resetThreeMock(): void {
  MockScene.instances.length = 0;
  MockGridHelper.instances.length = 0;
  MockCanvasTexture.created = 0;
  MockCanvasTexture.instances.length = 0;
  MockWebGLRenderer.instances.length = 0;
}

export const LinearFilter = 1006;
export const DoubleSide = 2;
export const LinearSRGBColorSpace = 'srgb-linear';
export const NoToneMapping = 0;

export {
  MockAxesHelper as AxesHelper,
  MockBoxGeometry as BoxGeometry,
  MockBufferGeometry as BufferGeometry,
  MockCanvasTexture as CanvasTexture,
  MockCatmullRomCurve3 as CatmullRomCurve3,
  MockColor as Color,
  MockCylinderGeometry as CylinderGeometry,
  MockDirectionalLight as DirectionalLight,
  MockFog as Fog,
  MockGridHelper as GridHelper,
  MockObject3D as Object3D,
  MockObject3D as Group,
  MockHemisphereLight as HemisphereLight,
  MockLine as Line,
  MockLineBasicMaterial as LineBasicMaterial,
  MockLineDashedMaterial as LineDashedMaterial,
  MockMesh as Mesh,
  MockMeshBasicMaterial as MeshBasicMaterial,
  MockMeshLambertMaterial as MeshLambertMaterial,
  MockMeshPhongMaterial as MeshPhongMaterial,
  MockMaterial as Material,
  MockOctahedronGeometry as OctahedronGeometry,
  MockPerspectiveCamera as PerspectiveCamera,
  MockPlaneGeometry as PlaneGeometry,
  MockScene as Scene,
  MockSphereGeometry as SphereGeometry,
  MockSprite as Sprite,
  MockSpriteMaterial as SpriteMaterial,
  MockTorusGeometry as TorusGeometry,
  MockVector3 as Vector3,
  MockWebGLRenderer as WebGLRenderer,
};
