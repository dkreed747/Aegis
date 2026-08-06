import {
  AxesHelper,
  BoxGeometry,
  BufferGeometry,
  CanvasTexture,
  CatmullRomCurve3,
  Color,
  CylinderGeometry,
  DirectionalLight,
  DoubleSide,
  Fog,
  GridHelper,
  Group,
  HemisphereLight,
  Line,
  LineBasicMaterial,
  LineDashedMaterial,
  LinearFilter,
  LinearSRGBColorSpace,
  Mesh,
  MeshBasicMaterial,
  MeshLambertMaterial,
  MeshPhongMaterial,
  NoToneMapping,
  OctahedronGeometry,
  PerspectiveCamera,
  PlaneGeometry,
  Scene,
  SphereGeometry,
  Sprite,
  SpriteMaterial,
  TorusGeometry,
  Vector3,
  WebGLRenderer,
} from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';

import type { WorldTheme } from '@/theme/themes';
import type { Material, Object3D } from 'three';

export interface WorldEnuPoint {
  e: number;
  n: number;
  y: number;
}

export interface WorldContact {
  id: string;
  label: string;
  point: WorldEnuPoint;
}

const DEG_TO_RAD = Math.PI / 180;

const WORLD_EXTENT = 240;
const GRID_DIVISIONS = 24;
const GRID_OPACITY = 0.16;
const WATER_OPACITY = 0.07;
const FLOOR_SEGMENTS = 36;
const FOG_NEAR = 50;

const CAMERA_FOV = 55;
const CAMERA_NEAR = 0.1;
const CAMERA_FAR = 2000;

const DASH_SIZE = 0.6;
const GAP_SIZE = 0.45;
const ROUTE_OPACITY = 0.28;
const RING_NEXT_OPACITY = 0.95;
const RING_OTHER_OPACITY = 0.4;
const TRAIL_OPACITY = 0.9;
const TRAIL_DIVISIONS = 60;
const REF_LINE_COLOR = 0x9aa0a8;
const REF_LINE_OPACITY = 0.5;

const CONTACT_COLOR = 0xd9a13f;
const CONTACT_LABEL_COLOR = '#d9a13f';
const CONTACT_RADIUS = 0.9;
const CONTACT_LABEL_RISE = 1.8;

const MODEL_SCALE = 0.05;

const LABEL_WIDTH = 160;
const LABEL_HEIGHT = 48;
const LABEL_FONT = '600 22px Consolas, monospace';
const LABEL_REDRAW_MIN_MS = 200;

const DEFAULT_DEPTH_M = 7.6;
const DEFAULT_ALT_M = 10.4;

const CONTROLS_DAMPING = 0.08;
const CONTROLS_MIN_DISTANCE = 4;
const CONTROLS_MAX_DISTANCE = 140;

const FALLBACK_WIDTH = 300;
const FALLBACK_HEIGHT = 150;

// Scene basis: x = north, y = up, z = east (right-handed; north x up = east),
// so rotation.y = -yaw turns the +x-facing hull from north toward east.
function toVec3(p: WorldEnuPoint): Vector3 {
  return new Vector3(p.n, p.y, p.e);
}

interface SpriteLabel {
  sprite: Sprite;
  material: SpriteMaterial;
  texture: CanvasTexture;
  canvas: HTMLCanvasElement;
  text: string;
  color: string;
}

function drawLabel(label: SpriteLabel, text: string, color: string): void {
  if (label.text === text && label.color === color) {
    return;
  }
  const ctx = label.canvas.getContext('2d');
  if (ctx === null) {
    return;
  }
  ctx.clearRect(0, 0, LABEL_WIDTH, LABEL_HEIGHT);
  ctx.font = LABEL_FONT;
  ctx.fillStyle = color;
  ctx.textBaseline = 'middle';
  ctx.fillText(text, 6, LABEL_HEIGHT / 2);
  label.texture.needsUpdate = true;
  label.text = text;
  label.color = color;
}

function makeLabel(text: string, color: string): SpriteLabel {
  const canvas = document.createElement('canvas');
  canvas.width = LABEL_WIDTH;
  canvas.height = LABEL_HEIGHT;
  const texture = new CanvasTexture(canvas);
  texture.minFilter = LinearFilter;
  const material = new SpriteMaterial({ map: texture, transparent: true, depthTest: false });
  const sprite = new Sprite(material);
  sprite.scale.set(5, 1.5, 1);
  const label: SpriteLabel = { sprite, material, texture, canvas, text: '', color: '' };
  drawLabel(label, text, color);
  return label;
}

function disposeLabel(label: SpriteLabel): void {
  label.texture.dispose();
  label.material.dispose();
}

function capsule(radius: number, length: number, material: Material): Group {
  const group = new Group();
  const cylinder = new Mesh(new CylinderGeometry(radius, radius, length, 32), material);
  cylinder.rotation.z = Math.PI / 2;
  const nose = new Mesh(new SphereGeometry(radius, 24, 24), material);
  nose.position.x = length / 2;
  const tail = new Mesh(new SphereGeometry(radius, 24, 24), material);
  tail.position.x = -length / 2;
  group.add(cylinder, nose, tail);
  return group;
}

// Reference uuv-visualization model at 100x, scaled to ~6 m (docs/design/aegis-world.js).
function buildVehicle(): Group {
  const hullMat = new MeshPhongMaterial({ color: 0x99a3ad, shininess: 60 });
  const darkMat = new MeshPhongMaterial({ color: 0x5b6570, shininess: 40 });
  const model = new Group();
  model.add(capsule(10, 100, hullMat));
  const port = capsule(2, 60, darkMat);
  port.position.z = -10;
  const starboard = capsule(2, 60, darkMat);
  starboard.position.z = 10;
  const prop = new Mesh(new CylinderGeometry(5, 5, 2.5, 24), darkMat);
  prop.rotation.z = Math.PI / 2;
  prop.position.x = -60;
  const elevator = new Mesh(new BoxGeometry(8, 3, 28), hullMat);
  elevator.position.x = -45;
  const tower = new Mesh(new BoxGeometry(15, 15, 10), hullMat);
  tower.position.set(-40, 7.5, 0);
  model.add(port, starboard, prop, elevator, tower, new AxesHelper(70));
  model.scale.setScalar(MODEL_SCALE);
  const sub = new Group();
  sub.add(model);
  return sub;
}

// The mock displaced legacy Geometry.vertices; the class is gone, so the same
// relief is written through the position attribute (PROVENANCE.md).
function buildFloorGeometry(): PlaneGeometry {
  const geometry = new PlaneGeometry(WORLD_EXTENT, WORLD_EXTENT, FLOOR_SEGMENTS, FLOOR_SEGMENTS);
  geometry.rotateX(-Math.PI / 2);
  const position = geometry.getAttribute('position');
  for (let i = 0; i < position.count; i += 1) {
    const x = position.getX(i);
    const z = position.getZ(i);
    position.setY(
      i,
      Math.sin(x * 0.11) * Math.cos(z * 0.09) * 0.9 + Math.sin(x * 0.031 + z * 0.045) * 1.4,
    );
  }
  position.needsUpdate = true;
  geometry.computeVertexNormals();
  return geometry;
}

function disposeObjectResources(obj: Object3D): void {
  const geometry = (obj as Object3D & { geometry?: BufferGeometry }).geometry;
  geometry?.dispose();
  const material = (obj as Object3D & { material?: Material | Material[] }).material;
  const materials = Array.isArray(material) ? material : material === undefined ? [] : [material];
  for (const mat of materials) {
    const map = (mat as Material & { map?: { dispose(): void } | null }).map;
    map?.dispose();
    mat.dispose();
  }
}

export class WorldScene {
  private readonly scene = new Scene();
  private readonly camera: PerspectiveCamera;
  private readonly nowMs: () => number;

  private renderer: WebGLRenderer | null = null;
  private controls: OrbitControls | null = null;
  private host: HTMLElement | null = null;
  private observer: ResizeObserver | null = null;
  private rafId: number | null = null;
  private disposed = false;

  private theme: WorldTheme;
  private depth = DEFAULT_DEPTH_M;
  private alt = DEFAULT_ALT_M;

  private grid: GridHelper | null = null;
  private readonly waterMat: MeshBasicMaterial;
  private readonly floorMat: MeshLambertMaterial;
  private readonly floor: Mesh;
  private readonly sub: Group;

  private readonly trailMat: LineBasicMaterial;
  private readonly trail: Line;
  private readonly routeLine: Line;
  private readonly ringGeometry: TorusGeometry;
  private readonly nextRingMat: MeshBasicMaterial;
  private readonly otherRingMat: MeshBasicMaterial;
  private rings: Mesh[] = [];

  private readonly depthLine: Line;
  private readonly altLine: Line;
  private readonly depthLabel: SpriteLabel;
  private readonly altLabel: SpriteLabel;
  private labelsDirty = false;
  private lastLabelDrawMs: number;

  private readonly contactGroup = new Group();
  private readonly contactGeometry: OctahedronGeometry;
  private readonly contactMat: MeshBasicMaterial;
  private contactLabels: SpriteLabel[] = [];

  constructor(theme: WorldTheme, nowMs: () => number = () => performance.now()) {
    this.theme = theme;
    this.nowMs = nowMs;

    this.camera = new PerspectiveCamera(CAMERA_FOV, 1, CAMERA_NEAR, CAMERA_FAR);
    this.camera.position.set(-15, 3, 17);

    this.scene.add(new HemisphereLight(0xbcc7d6, 0x14161a, 0.95));
    const sun = new DirectionalLight(0xffffff, 0.55);
    sun.position.set(-30, 40, 20);
    this.scene.add(sun);

    this.waterMat = new MeshBasicMaterial({
      transparent: true,
      opacity: WATER_OPACITY,
      side: DoubleSide,
      depthWrite: false,
    });
    const water = new Mesh(new PlaneGeometry(WORLD_EXTENT, WORLD_EXTENT), this.waterMat);
    water.rotation.x = -Math.PI / 2;
    this.scene.add(water);

    this.floorMat = new MeshLambertMaterial();
    this.floor = new Mesh(buildFloorGeometry(), this.floorMat);
    this.scene.add(this.floor);

    this.sub = buildVehicle();
    this.sub.rotation.order = 'YZX';
    this.scene.add(this.sub);

    this.trailMat = new LineBasicMaterial({ transparent: true, opacity: TRAIL_OPACITY });
    this.trail = new Line(new BufferGeometry(), this.trailMat);
    this.trail.visible = false;
    this.scene.add(this.trail);

    this.routeLine = new Line(
      new BufferGeometry(),
      new LineDashedMaterial({
        color: 0xffffff,
        dashSize: DASH_SIZE,
        gapSize: GAP_SIZE,
        transparent: true,
        opacity: ROUTE_OPACITY,
      }),
    );
    this.routeLine.visible = false;
    this.scene.add(this.routeLine);

    this.ringGeometry = new TorusGeometry(1, 0.09, 8, 28);
    this.nextRingMat = new MeshBasicMaterial({ transparent: true, opacity: RING_NEXT_OPACITY });
    this.otherRingMat = new MeshBasicMaterial({ transparent: true, opacity: RING_OTHER_OPACITY });

    const refMat = new LineDashedMaterial({
      color: REF_LINE_COLOR,
      dashSize: DASH_SIZE,
      gapSize: GAP_SIZE,
      transparent: true,
      opacity: REF_LINE_OPACITY,
    });
    this.depthLine = new Line(new BufferGeometry(), refMat);
    this.altLine = new Line(new BufferGeometry(), refMat);
    this.scene.add(this.depthLine, this.altLine);

    this.contactGeometry = new OctahedronGeometry(CONTACT_RADIUS);
    this.contactMat = new MeshBasicMaterial({ color: CONTACT_COLOR, wireframe: true });
    this.scene.add(this.contactGroup);

    this.depthLabel = makeLabel(this.depthText(), theme.ink);
    this.altLabel = makeLabel(this.altText(), theme.ink);
    this.scene.add(this.depthLabel.sprite, this.altLabel.sprite);
    this.lastLabelDrawMs = nowMs();

    this.applyTheme(theme);
    this.syncDepthGeometry();
  }

  mount(el: HTMLElement): void {
    if (this.disposed) {
      return;
    }
    if (this.renderer === null) {
      this.renderer = new WebGLRenderer({ antialias: true });
      this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
      // Closest match to the r121 prototype (pre-color-management, no tone mapping);
      // visual sign-off awaits the requested reference screenshots.
      this.renderer.outputColorSpace = LinearSRGBColorSpace;
      this.renderer.toneMapping = NoToneMapping;
      this.controls = new OrbitControls(this.camera, this.renderer.domElement);
      this.controls.target.set(0, -this.depth, 0);
      this.controls.enableDamping = true;
      this.controls.dampingFactor = CONTROLS_DAMPING;
      this.controls.minDistance = CONTROLS_MIN_DISTANCE;
      this.controls.maxDistance = CONTROLS_MAX_DISTANCE;
    }
    this.attach(el);
  }

  reparent(el: HTMLElement): void {
    if (this.renderer === null) {
      this.mount(el);
      return;
    }
    this.attach(el);
  }

  unmount(): void {
    this.stopLoop();
    this.observer?.disconnect();
    this.observer = null;
    this.renderer?.domElement.remove();
    this.host = null;
  }

  dispose(): void {
    if (this.disposed) {
      return;
    }
    this.disposed = true;
    this.unmount();
    this.scene.traverse(disposeObjectResources);
    this.ringGeometry.dispose();
    this.contactGeometry.dispose();
    this.nextRingMat.dispose();
    this.otherRingMat.dispose();
    this.contactMat.dispose();
    this.controls?.dispose();
    this.controls = null;
    if (this.renderer !== null) {
      this.renderer.dispose();
      this.renderer.forceContextLoss();
      this.renderer = null;
    }
  }

  applyTheme(theme: WorldTheme): void {
    this.theme = theme;
    this.scene.background = new Color(theme.bg);
    this.scene.fog = new Fog(theme.bg, FOG_NEAR, theme.fogFar);
    this.waterMat.color.setHex(theme.water);
    this.floorMat.color.setHex(theme.floor);
    this.trailMat.color.setHex(theme.water);
    this.nextRingMat.color.setHex(theme.water);
    this.otherRingMat.color.set(theme.ink);
    // GridHelper bakes its colors into a vertex attribute, so recoloring means
    // rebuilding the helper and disposing the one it replaces (PROVENANCE.md).
    if (this.grid !== null) {
      this.scene.remove(this.grid);
      this.grid.geometry.dispose();
      this.grid.material.dispose();
    }
    this.grid = new GridHelper(WORLD_EXTENT, GRID_DIVISIONS, theme.grid, theme.grid);
    this.grid.material.transparent = true;
    this.grid.material.opacity = GRID_OPACITY;
    this.scene.add(this.grid);
    this.redrawDepthLabels();
  }

  applyPose(rollDeg: number, pitchDeg: number, yawDeg: number): void {
    this.sub.rotation.y = -yawDeg * DEG_TO_RAD;
    this.sub.rotation.z = pitchDeg * DEG_TO_RAD;
    this.sub.rotation.x = rollDeg * DEG_TO_RAD;
  }

  applyDepth(depthM: number, altM: number): void {
    if (!Number.isFinite(depthM) || !Number.isFinite(altM)) {
      return;
    }
    if (depthM === this.depth && altM === this.alt) {
      return;
    }
    this.depth = depthM;
    this.alt = altM;
    this.syncDepthGeometry();
    if (this.nowMs() - this.lastLabelDrawMs >= LABEL_REDRAW_MIN_MS) {
      this.redrawDepthLabels();
    } else {
      this.labelsDirty = true;
    }
  }

  setRoute(points: readonly WorldEnuPoint[], nextIndex: number): void {
    for (const ring of this.rings) {
      this.scene.remove(ring);
    }
    this.rings = [];
    const vecs = points.map(toVec3);
    this.routeLine.visible = vecs.length >= 2;
    rebuildLine(this.routeLine, vecs, true);
    points.forEach((point, i) => {
      const ring = new Mesh(
        this.ringGeometry,
        i === nextIndex ? this.nextRingMat : this.otherRingMat,
      );
      ring.rotation.x = Math.PI / 2;
      ring.position.set(point.n, point.y, point.e);
      this.scene.add(ring);
      this.rings.push(ring);
    });
  }

  setBreadcrumb(points: readonly WorldEnuPoint[]): void {
    if (points.length < 2) {
      this.trail.visible = false;
      rebuildLine(this.trail, [], false);
      return;
    }
    this.trail.visible = true;
    const curve = new CatmullRomCurve3(points.map(toVec3));
    rebuildLine(this.trail, curve.getPoints(TRAIL_DIVISIONS), false);
  }

  setContacts(contacts: readonly WorldContact[]): void {
    for (const label of this.contactLabels) {
      disposeLabel(label);
    }
    this.contactLabels = [];
    this.contactGroup.clear();
    for (const contact of contacts) {
      const marker = new Mesh(this.contactGeometry, this.contactMat);
      marker.position.set(contact.point.n, contact.point.y, contact.point.e);
      const label = makeLabel(contact.label, CONTACT_LABEL_COLOR);
      label.sprite.position.set(
        contact.point.n,
        contact.point.y + CONTACT_LABEL_RISE,
        contact.point.e,
      );
      this.contactGroup.add(marker, label.sprite);
      this.contactLabels.push(label);
    }
  }

  resize(): void {
    if (this.renderer === null || this.host === null) {
      return;
    }
    const width = this.host.clientWidth || FALLBACK_WIDTH;
    const height = this.host.clientHeight || FALLBACK_HEIGHT;
    this.renderer.setSize(width, height);
    this.camera.aspect = width / height;
    this.camera.updateProjectionMatrix();
  }

  private attach(el: HTMLElement): void {
    if (this.renderer === null) {
      return;
    }
    this.host = el;
    if (this.renderer.domElement.parentElement !== el) {
      el.appendChild(this.renderer.domElement);
    }
    this.observer?.disconnect();
    this.observer = new ResizeObserver(() => {
      this.resize();
    });
    this.observer.observe(el);
    this.resize();
    this.startLoop();
  }

  private startLoop(): void {
    if (this.rafId !== null || this.renderer === null) {
      return;
    }
    const step = (): void => {
      this.rafId = requestAnimationFrame(step);
      if (this.labelsDirty && this.nowMs() - this.lastLabelDrawMs >= LABEL_REDRAW_MIN_MS) {
        this.redrawDepthLabels();
      }
      this.controls?.update();
      this.renderer?.render(this.scene, this.camera);
    };
    step();
  }

  private stopLoop(): void {
    if (this.rafId !== null) {
      cancelAnimationFrame(this.rafId);
      this.rafId = null;
    }
  }

  private syncDepthGeometry(): void {
    const subY = -this.depth;
    const floorY = subY - this.alt;
    this.sub.position.y = subY;
    this.floor.position.y = floorY;
    rebuildLine(this.depthLine, [new Vector3(0, subY + 0.7, 0), new Vector3(0, 0, 0)], true);
    rebuildLine(
      this.altLine,
      [new Vector3(0, subY - 0.7, 0), new Vector3(0, floorY + 1.2, 0)],
      true,
    );
    this.controls?.target.set(0, subY, 0);
    this.depthLabel.sprite.position.set(0.6, subY / 2, 0);
    this.altLabel.sprite.position.set(0.6, subY - this.alt / 2, 0);
  }

  // Labels redraw into their existing canvases at <=5 Hz; the prototype's
  // _apply() re-allocated two CanvasTextures per attribute change instead.
  private redrawDepthLabels(): void {
    drawLabel(this.depthLabel, this.depthText(), this.theme.ink);
    drawLabel(this.altLabel, this.altText(), this.theme.ink);
    this.lastLabelDrawMs = this.nowMs();
    this.labelsDirty = false;
  }

  private depthText(): string {
    return `${this.depth.toFixed(1)} m`;
  }

  private altText(): string {
    return `${this.alt.toFixed(1)} m`;
  }
}

function rebuildLine(line: Line, points: Vector3[], dashed: boolean): void {
  line.geometry.dispose();
  line.geometry = new BufferGeometry().setFromPoints(points);
  if (dashed) {
    line.computeLineDistances();
  }
}
