import { WorldScene } from '@/components/world/WorldScene';
import type { WorldEnuPoint } from '@/components/world/WorldScene';
import { toEnu } from '@/geo/enu';
import type { EnuOrigin } from '@/geo/enu';
import { useStore } from '@/store';
import { breadcrumbs } from '@/telemetry/breadcrumb';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import { WORLD_THEMES } from '@/theme/themes';
import type { PolylineShape, WireFeature } from '@/transport/wire';

export type WorldSlot = 'card' | 'expanded';

const TRAIL_POINT_CAP = 60;
const ROUTE_DEPTH_RESYNC_M = 1;
const DEFAULT_ALT_M = 10.4;

function findRouteFeature(features: readonly WireFeature[]): WireFeature | null {
  return features.find((f) => f.kindId === 'objective' && f.styleHint === 'route') ?? null;
}

// Waypoint point shapes drive the rings and the dashed line; the polyline is
// the fallback for routes that ship without discrete waypoints.
function routeEnuPoints(feature: WireFeature, origin: EnuOrigin, y: number): WorldEnuPoint[] {
  const points: WorldEnuPoint[] = [];
  for (const shape of feature.shapes) {
    if (shape.type === 'point') {
      const enu = toEnu(origin, shape.position[0], shape.position[1]);
      points.push({ e: enu.e, n: enu.n, y });
    }
  }
  if (points.length > 0) {
    return points;
  }
  const polyline = feature.shapes.find((s): s is PolylineShape => s.type === 'polyline');
  for (const p of polyline?.points ?? []) {
    const enu = toEnu(origin, p[0], p[1]);
    points.push({ e: enu.e, n: enu.n, y });
  }
  return points;
}

function wireLiveData(scene: WorldScene): () => void {
  let crumbVersion = -1;
  let lastAltM = DEFAULT_ALT_M;
  let routeOrigin: EnuOrigin | null = null;
  let routeDepthM = 0;

  const syncRoute = (): void => {
    const origin = breadcrumbs.origin();
    const depthM = telemetryBus.latestPose.depth ?? 0;
    routeOrigin = origin;
    routeDepthM = depthM;
    if (origin === null) {
      scene.setRoute([], 0);
      return;
    }
    const feature = findRouteFeature(useStore.getState().features);
    if (feature === null) {
      scene.setRoute([], 0);
      return;
    }
    // Route rides at vehicle depth this phase; the wire carries no leg
    // progress yet, so the first waypoint renders as next.
    scene.setRoute(routeEnuPoints(feature, origin, -depthM), 0);
  };

  const onBus = (): void => {
    const pose = telemetryBus.latestPose;
    scene.applyPose(pose.roll ?? 0, pose.pitch ?? 0, pose.hdgTrue ?? 0);
    if (pose.depth !== null) {
      lastAltM = pose.alt ?? lastAltM;
      scene.applyDepth(pose.depth, lastAltM);
    }
    const origin = breadcrumbs.origin();
    if (origin !== null && breadcrumbs.version() !== crumbVersion) {
      crumbVersion = breadcrumbs.version();
      const y = -(pose.depth ?? 0);
      const recent = breadcrumbs.positions().slice(-TRAIL_POINT_CAP);
      scene.setBreadcrumb(
        recent.map(([lon, lat]) => {
          const enu = toEnu(origin, lat, lon);
          return { e: enu.e, n: enu.n, y };
        }),
      );
    }
    if (
      origin !== routeOrigin ||
      Math.abs((pose.depth ?? 0) - routeDepthM) > ROUTE_DEPTH_RESYNC_M
    ) {
      syncRoute();
    }
  };

  const offBus = telemetryBus.subscribe(onBus);
  const offStore = useStore.subscribe((state, prev) => {
    if (state.theme !== prev.theme) {
      scene.applyTheme(WORLD_THEMES[state.theme]);
    }
    if (state.features !== prev.features) {
      syncRoute();
    }
  });
  // The backend has no contact topic yet; the pipeline stays primed with an empty list.
  scene.setContacts([]);
  syncRoute();
  onBus();
  return () => {
    offBus();
    offStore();
  };
}

const claims = new Map<WorldSlot, HTMLElement>();
let singleton: { scene: WorldScene; unwire: () => void } | null = null;
let killTimer: number | null = null;

function activeHost(): HTMLElement | undefined {
  return claims.get('expanded') ?? claims.get('card');
}

export function claimWorldSlot(slot: WorldSlot, el: HTMLElement): void {
  if (killTimer !== null) {
    window.clearTimeout(killTimer);
    killTimer = null;
  }
  claims.set(slot, el);
  if (singleton === null) {
    const scene = new WorldScene(WORLD_THEMES[useStore.getState().theme]);
    singleton = { scene, unwire: wireLiveData(scene) };
  }
  const host = activeHost();
  if (host !== undefined) {
    singleton.scene.mount(host);
  }
}

export function releaseWorldSlot(slot: WorldSlot): void {
  claims.delete(slot);
  if (singleton === null) {
    return;
  }
  const host = activeHost();
  if (host !== undefined) {
    singleton.scene.reparent(host);
    return;
  }
  singleton.scene.unmount();
  // Teardown is deferred a tick: StrictMode remounts and card<->expanded DOM
  // moves reclaim immediately, and only a real close reaches dispose().
  killTimer = window.setTimeout(() => {
    killTimer = null;
    if (activeHost() === undefined && singleton !== null) {
      singleton.unwire();
      singleton.scene.dispose();
      singleton = null;
    }
  }, 0);
}

export function resetWorldForTests(): void {
  claims.clear();
  if (killTimer !== null) {
    window.clearTimeout(killTimer);
    killTimer = null;
  }
  if (singleton !== null) {
    singleton.unwire();
    singleton.scene.dispose();
    singleton = null;
  }
}
