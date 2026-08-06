// jsdom ships no 2D canvas context; WorldScene sprite labels draw into one.
// The stub records draw calls so tests can assert in-place label redraws.
export class Canvas2DStub {
  font = '';
  fillStyle = '';
  textBaseline = '';
  readonly fillTextCalls: [string, number, number][] = [];
  readonly clearRectCalls: [number, number, number, number][] = [];
  readonly drawImageCalls: [unknown, number, number][] = [];

  fillText(text: string, x: number, y: number): void {
    this.fillTextCalls.push([text, x, y]);
  }

  drawImage(image: unknown, x: number, y: number): void {
    this.drawImageCalls.push([image, x, y]);
  }

  clearRect(x: number, y: number, width: number, height: number): void {
    this.clearRectCalls.push([x, y, width, height]);
  }

  measureText(text: string): { width: number } {
    return { width: text.length * 10 };
  }
}

const stubs = new WeakMap<HTMLCanvasElement, Canvas2DStub>();

export function canvas2DStubFor(canvas: HTMLCanvasElement): Canvas2DStub {
  let stub = stubs.get(canvas);
  if (stub === undefined) {
    stub = new Canvas2DStub();
    stubs.set(canvas, stub);
  }
  return stub;
}

export function installCanvas2DStub(): void {
  HTMLCanvasElement.prototype.getContext = function getContext(this: HTMLCanvasElement) {
    return canvas2DStubFor(this) as unknown as CanvasRenderingContext2D;
  } as unknown as typeof HTMLCanvasElement.prototype.getContext;
}
