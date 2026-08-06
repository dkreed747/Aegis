import { MockVector3 } from './three-mock';

// Recording stand-in for three/examples/jsm/controls/OrbitControls.js.
export class OrbitControls {
  static instances: OrbitControls[] = [];

  target = new MockVector3();
  enableDamping = false;
  dampingFactor = 0;
  minDistance = 0;
  maxDistance = Infinity;
  updateCalls = 0;
  disposed = false;

  constructor(
    public camera: unknown,
    public domElement: unknown,
  ) {
    OrbitControls.instances.push(this);
  }

  update(): void {
    this.updateCalls += 1;
  }

  dispose(): void {
    this.disposed = true;
  }
}

export function resetOrbitControlsMock(): void {
  OrbitControls.instances.length = 0;
}
