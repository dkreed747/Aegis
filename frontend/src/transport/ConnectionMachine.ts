export type ConnState =
  'idle' | 'connecting' | 'awaitingHello' | 'live' | 'stalled' | 'reconnecting';

export type ConnEventType =
  'CONNECT' | 'ES_OPEN' | 'HELLO' | 'TICK' | 'ES_ERROR' | 'WATCHDOG_TIMEOUT' | 'DISCONNECT';

export type ConnEffect = { type: 'resync' } | { type: 'clearSession' };

export interface ConnResult {
  state: ConnState;
  effects: ConnEffect[];
}

export function reduceConnection(state: ConnState, event: ConnEventType): ConnResult {
  switch (event) {
    case 'DISCONNECT':
      return { state: 'idle', effects: state === 'idle' ? [] : [{ type: 'clearSession' }] };
    case 'CONNECT':
      return state === 'idle' ? { state: 'connecting', effects: [] } : { state, effects: [] };
    case 'ES_OPEN':
      return state === 'connecting' || state === 'reconnecting'
        ? { state: 'awaitingHello', effects: [] }
        : { state, effects: [] };
    case 'HELLO':
      return state === 'idle' || state === 'connecting'
        ? { state, effects: [] }
        : { state: 'live', effects: [{ type: 'resync' }] };
    case 'TICK':
      return state === 'stalled' ? { state: 'live', effects: [] } : { state, effects: [] };
    case 'ES_ERROR':
      return state === 'idle' ? { state, effects: [] } : { state: 'reconnecting', effects: [] };
    case 'WATCHDOG_TIMEOUT':
      return state === 'live' ? { state: 'stalled', effects: [] } : { state, effects: [] };
  }
}
