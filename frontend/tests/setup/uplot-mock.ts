export type MockAlignedData = [ArrayLike<number>, ...ArrayLike<number | null>[]];

export interface MockScaleLimits {
  min: number;
  max: number;
}

export class MockUPlot {
  static instances: MockUPlot[] = [];

  readonly opts: Record<string, unknown>;
  readonly root = document.createElement('div');
  readonly setDataCalls: [MockAlignedData, boolean | undefined][] = [];
  readonly setScaleCalls: [string, MockScaleLimits][] = [];
  readonly setSizeCalls: { width: number; height: number }[] = [];
  redrawCalls = 0;
  destroyed = false;
  data: MockAlignedData = [[]];

  constructor(opts: Record<string, unknown>, data?: MockAlignedData, target?: HTMLElement) {
    this.opts = opts;
    if (data !== undefined) {
      this.data = data;
    }
    target?.appendChild(this.root);
    MockUPlot.instances.push(this);
  }

  setData(data: MockAlignedData, resetScales?: boolean): void {
    this.data = data;
    this.setDataCalls.push([data, resetScales]);
  }

  setScale(key: string, limits: MockScaleLimits): void {
    this.setScaleCalls.push([key, limits]);
  }

  setSize(size: { width: number; height: number }): void {
    this.setSizeCalls.push(size);
  }

  redraw(): void {
    this.redrawCalls += 1;
  }

  destroy(): void {
    this.destroyed = true;
    this.root.remove();
  }
}

export default MockUPlot;
