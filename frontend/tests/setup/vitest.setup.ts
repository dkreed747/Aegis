import '@testing-library/jest-dom/vitest';

import { installCanvas2DStub } from './canvas2d-stub';

class StubEventSource {
  static readonly CONNECTING = 0;
  static readonly OPEN = 1;
  static readonly CLOSED = 2;

  onopen: ((ev: Event) => void) | null = null;
  onerror: ((ev: Event) => void) | null = null;
  onmessage: ((ev: MessageEvent) => void) | null = null;
  readyState = 0;
  readonly url: string;
  readonly withCredentials = false;

  private readonly listeners = new Map<string, Set<EventListener>>();

  constructor(url: string | URL) {
    this.url = String(url);
  }

  addEventListener(type: string, listener: EventListener): void {
    let set = this.listeners.get(type);
    if (set === undefined) {
      set = new Set();
      this.listeners.set(type, set);
    }
    set.add(listener);
  }

  removeEventListener(type: string, listener: EventListener): void {
    this.listeners.get(type)?.delete(listener);
  }

  dispatchEvent(event: Event): boolean {
    for (const listener of this.listeners.get(event.type) ?? []) {
      listener(event);
    }
    return true;
  }

  close(): void {
    this.readyState = StubEventSource.CLOSED;
  }
}

// jsdom has no EventSource; SseDataSource needs a constructible stand-in.
if (!('EventSource' in globalThis)) {
  Object.defineProperty(globalThis, 'EventSource', {
    value: StubEventSource,
    writable: true,
    configurable: true,
  });
}

installCanvas2DStub();

class StubResizeObserver {
  observe(): void {}
  unobserve(): void {}
  disconnect(): void {}
}

// jsdom has no ResizeObserver; WorldScene observes its host for resizes.
if (!('ResizeObserver' in globalThis)) {
  Object.defineProperty(globalThis, 'ResizeObserver', {
    value: StubResizeObserver,
    writable: true,
    configurable: true,
  });
}
