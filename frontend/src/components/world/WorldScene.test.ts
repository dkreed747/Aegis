import { WorldScene } from '@/components/world/WorldScene';
import { WORLD_THEMES } from '@/theme/themes';

import { canvas2DStubFor } from '../../../tests/setup/canvas2d-stub';
import { OrbitControls, resetOrbitControlsMock } from '../../../tests/setup/orbit-controls-mock';
import {
  MockCanvasTexture,
  MockGridHelper,
  MockLine,
  MockLineDashedMaterial,
  MockMesh,
  MockMeshLambertMaterial,
  MockObject3D,
  MockPerspectiveCamera,
  MockScene,
  MockTorusGeometry,
  MockWebGLRenderer,
  resetThreeMock,
} from '../../../tests/setup/three-mock';

const DEG = Math.PI / 180;

function lastScene(): MockScene {
  return MockScene.instances[MockScene.instances.length - 1] as MockScene;
}

function subGroup(scene: MockScene): MockObject3D {
  return scene.children.find((c) => c.rotation.order === 'YZX') as MockObject3D;
}

function floorMesh(scene: MockScene): MockMesh {
  return scene.children.find(
    (c): c is MockMesh => c instanceof MockMesh && c.material instanceof MockMeshLambertMaterial,
  ) as MockMesh;
}

function refLines(scene: MockScene): [MockLine, MockLine] {
  return scene.children.filter(
    (c): c is MockLine =>
      c instanceof MockLine &&
      c.material instanceof MockLineDashedMaterial &&
      c.material.opacity === 0.5,
  ) as [MockLine, MockLine];
}

function ringMeshes(scene: MockScene): MockMesh[] {
  return scene.children.filter(
    (c): c is MockMesh => c instanceof MockMesh && c.geometry instanceof MockTorusGeometry,
  );
}

describe('WorldScene', () => {
  beforeEach(() => {
    resetThreeMock();
    resetOrbitControlsMock();
  });

  it('builds the r121 reference scene and configures renderer and controls on mount', () => {
    // GIVEN: a scene built with the dark theme
    const scene = new WorldScene(WORLD_THEMES.dark);

    // WHEN: it mounts into a host element
    const host = document.createElement('div');
    scene.mount(host);

    // THEN: one renderer exists, tuned to the legacy r121 output
    expect(MockWebGLRenderer.instances).toHaveLength(1);
    const renderer = MockWebGLRenderer.instances[0] as MockWebGLRenderer;
    expect(renderer.domElement.parentElement).toBe(host);
    expect(renderer.outputColorSpace).toBe('srgb-linear');
    expect(renderer.toneMapping).toBe(0);

    // THEN: the camera and controls match the reference values
    const controls = OrbitControls.instances[0] as OrbitControls;
    const camera = controls.camera as MockPerspectiveCamera;
    expect(camera.fov).toBe(55);
    expect(camera.position).toMatchObject({ x: -15, y: 3, z: 17 });
    expect(controls.enableDamping).toBe(true);
    expect(controls.dampingFactor).toBeCloseTo(0.08);
    expect(controls.minDistance).toBe(4);
    expect(controls.maxDistance).toBe(140);
    expect(controls.target.y).toBeCloseTo(-7.6);

    // THEN: the grid is vertex-baked from the theme color and the floor has relief
    const grid = MockGridHelper.instances[0] as MockGridHelper;
    expect(grid.color1).toBe(WORLD_THEMES.dark.grid);
    expect(grid.material.opacity).toBeCloseTo(0.16);
    const floorGeometry = floorMesh(lastScene()).geometry;
    expect(floorGeometry.computeVertexNormalsCalls).toBe(1);
    const position = floorGeometry.attributes['position'];
    expect(position?.ys.some((y) => Math.abs(y) > 0.01)).toBe(true);

    scene.dispose();
  });

  it('applies pose per-frame without allocating anything', () => {
    // GIVEN: a built scene with its two depth/alt label textures
    const scene = new WorldScene(WORLD_THEMES.dark);
    const texturesBefore = MockCanvasTexture.created;

    // WHEN: 100 poses stream through
    for (let i = 0; i < 100; i += 1) {
      scene.applyPose(i * 0.1, -i * 0.05, i);
    }

    // THEN: no textures were allocated and the sub carries the last pose in YZX order
    expect(MockCanvasTexture.created).toBe(texturesBefore);
    const sub = subGroup(lastScene());
    expect(sub.rotation.order).toBe('YZX');
    expect(sub.rotation.y).toBeCloseTo(-99 * DEG);
    expect(sub.rotation.z).toBeCloseTo(-99 * 0.05 * DEG);
    expect(sub.rotation.x).toBeCloseTo(9.9 * DEG);

    scene.dispose();
  });

  it('moves the sub and floor and rebuilds the reference lines on applyDepth', () => {
    // GIVEN: a mounted scene with a controllable clock past the label throttle
    let nowMs = 0;
    const scene = new WorldScene(WORLD_THEMES.dark, () => nowMs);
    const host = document.createElement('div');
    scene.mount(host);
    const mock = lastScene();
    const [depthLine, altLine] = refLines(mock);
    const oldDepthGeometry = depthLine.geometry;
    const distanceCallsBefore = depthLine.computeLineDistancesCalls;
    const texturesBefore = MockCanvasTexture.created;

    // WHEN: depth 12 m and altitude 8 m arrive
    nowMs = 1000;
    scene.applyDepth(12, 8);

    // THEN: the sub group and seafloor moved
    expect(subGroup(mock).position.y).toBe(-12);
    expect(floorMesh(mock).position.y).toBe(-20);

    // THEN: both dashed reference lines were rebuilt via setFromPoints + computeLineDistances
    expect(depthLine.geometry).not.toBe(oldDepthGeometry);
    expect(oldDepthGeometry.disposed).toBe(true);
    expect(depthLine.geometry.setFromPointsCalls).toBe(1);
    expect(depthLine.geometry.points[0]?.y).toBeCloseTo(-11.3);
    expect(depthLine.geometry.points[1]?.y).toBeCloseTo(0);
    expect(altLine.geometry.points[0]?.y).toBeCloseTo(-12.7);
    expect(altLine.geometry.points[1]?.y).toBeCloseTo(-18.8);
    expect(depthLine.computeLineDistancesCalls).toBe(distanceCallsBefore + 1);

    // THEN: the orbit target follows the sub
    const controls = OrbitControls.instances[0] as OrbitControls;
    expect(controls.target.y).toBe(-12);

    // THEN: labels redrew into their existing canvases, no new textures
    expect(MockCanvasTexture.created).toBe(texturesBefore);
    const depthTexture = MockCanvasTexture.instances[0] as MockCanvasTexture;
    expect(depthTexture.needsUpdate).toBe(true);
    const stub = canvas2DStubFor(depthTexture.canvas);
    expect(stub.clearRectCalls.length).toBeGreaterThan(0);
    expect(stub.fillTextCalls.map(([text]) => text)).toContain('12.0 m');

    scene.dispose();
  });

  it('rebuilds and disposes the replaced grid on theme change', () => {
    // GIVEN: a dark-theme scene with its initial grid
    const scene = new WorldScene(WORLD_THEMES.dark);
    const first = MockGridHelper.instances[0] as MockGridHelper;
    const texturesBefore = MockCanvasTexture.created;

    // WHEN: the theme flips to light
    scene.applyTheme(WORLD_THEMES.light);

    // THEN: the old grid was removed and disposed, a light-color grid replaced it
    expect(MockGridHelper.instances).toHaveLength(2);
    expect(first.geometry.disposed).toBe(true);
    expect(first.material.disposed).toBe(true);
    const second = MockGridHelper.instances[1] as MockGridHelper;
    expect(second.color1).toBe(WORLD_THEMES.light.grid);
    expect(lastScene().children).not.toContain(first);
    expect(lastScene().children).toContain(second);

    // THEN: labels re-inked in place without new textures
    expect(MockCanvasTexture.created).toBe(texturesBefore);

    scene.dispose();
  });

  it('draws the dashed route with the next ring highlighted', () => {
    // GIVEN: a built scene
    const scene = new WorldScene(WORLD_THEMES.dark);

    // WHEN: a three-waypoint route arrives with waypoint 1 next
    scene.setRoute(
      [
        { e: 10, n: 5, y: -7 },
        { e: 20, n: 8, y: -7 },
        { e: 30, n: 9, y: -7 },
      ],
      1,
    );

    // THEN: three flat torus rings sit at (n, y, e), next one bright
    const mock = lastScene();
    const rings = ringMeshes(mock);
    expect(rings).toHaveLength(3);
    expect(rings[0]?.position).toMatchObject({ x: 5, y: -7, z: 10 });
    expect(rings[0]?.rotation.x).toBeCloseTo(Math.PI / 2);
    expect(rings[1]?.material.opacity).toBeCloseTo(0.95);
    expect(rings[0]?.material.opacity).toBeCloseTo(0.4);
    expect(rings[2]?.material.opacity).toBeCloseTo(0.4);

    // THEN: the dashed line runs through the waypoints
    const routeLine = mock.children.find(
      (c): c is MockLine => c instanceof MockLine && c.material.opacity === 0.28,
    ) as MockLine;
    expect(routeLine.visible).toBe(true);
    expect(routeLine.geometry.points).toEqual([
      { x: 5, y: -7, z: 10 },
      { x: 8, y: -7, z: 20 },
      { x: 9, y: -7, z: 30 },
    ]);
    expect(routeLine.computeLineDistancesCalls).toBeGreaterThan(0);

    // WHEN: the route is replaced by a single point
    scene.setRoute([{ e: 10, n: 5, y: -7 }], 0);

    // THEN: the old rings are gone and the line hides
    expect(ringMeshes(mock)).toHaveLength(1);
    expect(routeLine.visible).toBe(false);

    scene.dispose();
  });

  it('lays the breadcrumb curve through recent points', () => {
    // GIVEN: a built scene
    const scene = new WorldScene(WORLD_THEMES.dark);

    // WHEN: three track points arrive
    scene.setBreadcrumb([
      { e: 0, n: 0, y: -5 },
      { e: 10, n: 10, y: -5 },
      { e: 20, n: 15, y: -5 },
    ]);

    // THEN: a 61-point curve spans first to last at track depth
    const trail = lastScene().children.find(
      (c): c is MockLine => c instanceof MockLine && c.material.opacity === 0.9,
    ) as MockLine;
    expect(trail.visible).toBe(true);
    expect(trail.geometry.points).toHaveLength(61);
    expect(trail.geometry.points[0]).toMatchObject({ x: 0, y: -5, z: 0 });
    expect(trail.geometry.points[60]).toMatchObject({ x: 15, y: -5, z: 20 });

    // WHEN: the track empties
    scene.setBreadcrumb([]);

    // THEN: the trail hides
    expect(trail.visible).toBe(false);

    scene.dispose();
  });

  it('releases the WebGL context and scene resources on dispose', () => {
    // GIVEN: a mounted scene
    const scene = new WorldScene(WORLD_THEMES.dark);
    const host = document.createElement('div');
    scene.mount(host);
    const renderer = MockWebGLRenderer.instances[0] as MockWebGLRenderer;
    const controls = OrbitControls.instances[0] as OrbitControls;

    // WHEN: it is disposed
    scene.dispose();

    // THEN: renderer, context, controls and label textures are all released
    expect(renderer.disposed).toBe(true);
    expect(renderer.contextLost).toBe(true);
    expect(controls.disposed).toBe(true);
    expect(renderer.domElement.parentElement).toBeNull();
    expect((MockCanvasTexture.instances[0] as MockCanvasTexture).disposed).toBe(true);
  });
});
