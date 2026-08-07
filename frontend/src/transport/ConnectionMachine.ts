export type ConnState =
  'idle' | 'connecting' | 'awaitingHello' | 'live' | 'stalled' | 'reconnecting' | 'offline';

export type ConnEventType =
  | 'CONNECT'
  | 'ES_OPEN'
  | 'HELLO'
  | 'TICK'
  | 'ES_ERROR'
  | 'WATCHDOG_TIMEOUT'
  | 'LINK_TIMEOUT'
  | 'DISCONNECT';

export type ConnEffect = { type: 'resync' } | { type: 'clearSession' };

export interface ConnResult {
  state: ConnState;
  effects: ConnEffect[];
}

// States where we expect data but are not receiving it. A dropped link reaches
// 'stalled' at least as often as 'reconnecting': out-of-range TCP usually hangs
// rather than erroring, so the EventSource never fires onerror.
const LINK_PENDING: readonly ConnState[] = [
  'connecting',
  'awaitingHello',
  'reconnecting',
  'stalled',
];

export function isLinkPending(state: ConnState): boolean {
  return LINK_PENDING.includes(state);
}

export function reduceConnection(state: ConnState, event: ConnEventType): ConnResult {
  switch (event) {
    case 'DISCONNECT':
      return { state: 'idle', effects: state === 'idle' ? [] : [{ type: 'clearSession' }] };
    case 'CONNECT':
      return state === 'idle' ? { state: 'connecting', effects: [] } : { state, effects: [] };
    case 'ES_OPEN':
      return state === 'connecting' || state === 'reconnecting' || state === 'offline'
        ? { state: 'awaitingHello', effects: [] }
        : { state, effects: [] };
    case 'HELLO':
      return state === 'idle' || state === 'connecting'
        ? { state, effects: [] }
        : { state: 'live', effects: [{ type: 'resync' }] };
    case 'TICK':
      return state === 'stalled' || state === 'offline'
        ? { state: 'live', effects: [] }
        : { state, effects: [] };
    case 'ES_ERROR':
      return state === 'idle' || state === 'offline'
        ? { state, effects: [] }
        : { state: 'reconnecting', effects: [] };
    case 'WATCHDOG_TIMEOUT':
      return state === 'live' ? { state: 'stalled', effects: [] } : { state, effects: [] };
    case 'LINK_TIMEOUT':
      return isLinkPending(state) ? { state: 'offline', effects: [] } : { state, effects: [] };
  }
}
