import { useCallback, useSyncExternalStore } from 'react';

const DEFAULT_PERIOD_MS = 1000;

const NO_SUBSCRIPTION = () => () => {
  // Nothing to unsubscribe: the readout is off screen, so the clock does not tick.
};

// The wall clock as an external store: elapsed readouts advance without the
// caller owning an interval, and the value is always current rather than a
// period stale. Quantized to the period so repeated reads inside one period
// agree, which is what useSyncExternalStore requires of a snapshot.
export function useNowMs(enabled = true, periodMs: number = DEFAULT_PERIOD_MS): number {
  const subscribe = useCallback(
    (onChange: () => void) => {
      if (!enabled) {
        return NO_SUBSCRIPTION();
      }
      const id = window.setInterval(onChange, periodMs);
      return () => {
        window.clearInterval(id);
      };
    },
    [enabled, periodMs],
  );

  const snapshot = useCallback(() => Math.floor(Date.now() / periodMs) * periodMs, [periodMs]);

  return useSyncExternalStore(subscribe, snapshot, snapshot);
}
