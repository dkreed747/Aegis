const MIN_INTERVAL_MS = 100;

const pending = new Set<() => void>();
let timerId: number | null = null;
let rafId: number | null = null;
let lastRunMs = 0;

function runPending(): void {
  rafId = null;
  lastRunMs = Date.now();
  const fns = [...pending];
  pending.clear();
  for (const fn of fns) {
    fn();
  }
}

export function scheduleFrame(fn: () => void): void {
  pending.add(fn);
  if (timerId !== null || rafId !== null) {
    return;
  }
  const waitMs = Math.max(0, lastRunMs + MIN_INTERVAL_MS - Date.now());
  timerId = window.setTimeout(() => {
    timerId = null;
    rafId = window.requestAnimationFrame(runPending);
  }, waitMs);
}
