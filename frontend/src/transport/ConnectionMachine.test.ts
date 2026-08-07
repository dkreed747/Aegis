import { isLinkPending, reduceConnection } from '@/transport/ConnectionMachine';
import type { ConnEffect, ConnEventType, ConnState } from '@/transport/ConnectionMachine';

const STATES: ConnState[] = [
  'idle',
  'connecting',
  'awaitingHello',
  'live',
  'stalled',
  'reconnecting',
  'offline',
];

type Row = [ConnState, ConnEventType, ConnState, ConnEffect[]];

describe('reduceConnection', () => {
  it('walks the happy path connect -> hello -> live', () => {
    // GIVEN: a machine starting idle
    // WHEN: CONNECT, ES_OPEN, HELLO arrive in order
    const afterConnect = reduceConnection('idle', 'CONNECT');
    const afterOpen = reduceConnection(afterConnect.state, 'ES_OPEN');
    const afterHello = reduceConnection(afterOpen.state, 'HELLO');

    // THEN: it lands in live having emitted exactly one resync effect
    expect(afterConnect).toEqual({ state: 'connecting', effects: [] });
    expect(afterOpen).toEqual({ state: 'awaitingHello', effects: [] });
    expect(afterHello).toEqual({ state: 'live', effects: [{ type: 'resync' }] });
  });

  it('matches the full specified transition table', () => {
    // GIVEN: every specified (state, event) -> (state, effects) row
    const rows: Row[] = [
      ['idle', 'CONNECT', 'connecting', []],
      ['connecting', 'ES_OPEN', 'awaitingHello', []],
      ['reconnecting', 'ES_OPEN', 'awaitingHello', []],
      ['awaitingHello', 'HELLO', 'live', [{ type: 'resync' }]],
      ['live', 'HELLO', 'live', [{ type: 'resync' }]],
      ['stalled', 'HELLO', 'live', [{ type: 'resync' }]],
      ['reconnecting', 'HELLO', 'live', [{ type: 'resync' }]],
      ['live', 'WATCHDOG_TIMEOUT', 'stalled', []],
      ['stalled', 'TICK', 'live', []],
      ['live', 'TICK', 'live', []],
      ['connecting', 'ES_ERROR', 'reconnecting', []],
      ['awaitingHello', 'ES_ERROR', 'reconnecting', []],
      ['live', 'ES_ERROR', 'reconnecting', []],
      ['stalled', 'ES_ERROR', 'reconnecting', []],
      ['reconnecting', 'ES_ERROR', 'reconnecting', []],
      ['connecting', 'LINK_TIMEOUT', 'offline', []],
      ['awaitingHello', 'LINK_TIMEOUT', 'offline', []],
      ['reconnecting', 'LINK_TIMEOUT', 'offline', []],
      ['stalled', 'LINK_TIMEOUT', 'offline', []],
      ['offline', 'ES_OPEN', 'awaitingHello', []],
      ['offline', 'HELLO', 'live', [{ type: 'resync' }]],
      ['offline', 'TICK', 'live', []],
    ];

    for (const [state, event, nextState, effects] of rows) {
      // WHEN: the event is reduced in that state
      const result = reduceConnection(state, event);

      // THEN: the specified next state and effects come back
      expect({ state, event, result }).toEqual({
        state,
        event,
        result: { state: nextState, effects },
      });
    }
  });

  it('returns to idle with a clearSession effect on DISCONNECT from any active state', () => {
    for (const state of STATES) {
      // GIVEN: the machine in each state
      // WHEN: DISCONNECT is reduced
      const result = reduceConnection(state, 'DISCONNECT');

      // THEN: it lands idle; clearSession fires unless it was already idle
      expect(result.state).toBe('idle');
      expect(result.effects).toEqual(state === 'idle' ? [] : [{ type: 'clearSession' }]);
    }
  });

  it('ignores events that do not apply to the current state', () => {
    // GIVEN: (state, event) pairs outside the specified table
    const ignored: [ConnState, ConnEventType][] = [
      ['idle', 'ES_OPEN'],
      ['idle', 'HELLO'],
      ['idle', 'TICK'],
      ['idle', 'ES_ERROR'],
      ['idle', 'WATCHDOG_TIMEOUT'],
      ['connecting', 'CONNECT'],
      ['connecting', 'HELLO'],
      ['connecting', 'TICK'],
      ['connecting', 'WATCHDOG_TIMEOUT'],
      ['awaitingHello', 'CONNECT'],
      ['awaitingHello', 'ES_OPEN'],
      ['awaitingHello', 'TICK'],
      ['awaitingHello', 'WATCHDOG_TIMEOUT'],
      ['live', 'CONNECT'],
      ['live', 'ES_OPEN'],
      ['stalled', 'CONNECT'],
      ['stalled', 'ES_OPEN'],
      ['stalled', 'WATCHDOG_TIMEOUT'],
      ['reconnecting', 'CONNECT'],
      ['reconnecting', 'TICK'],
      ['reconnecting', 'WATCHDOG_TIMEOUT'],
      ['idle', 'LINK_TIMEOUT'],
      ['live', 'LINK_TIMEOUT'],
      ['offline', 'LINK_TIMEOUT'],
      ['offline', 'CONNECT'],
      ['offline', 'WATCHDOG_TIMEOUT'],
      // EventSource retries on its own cadence while out of range; each failed
      // attempt must not bounce the chip back to CONNECTING.
      ['offline', 'ES_ERROR'],
    ];

    for (const [state, event] of ignored) {
      // WHEN: the event is reduced
      const result = reduceConnection(state, event);

      // THEN: the state is unchanged and no effects fire
      expect({ state, event, result }).toEqual({ state, event, result: { state, effects: [] } });
    }
  });

  it('treats stalled as link-pending so a silently hung socket still escalates', () => {
    // GIVEN: every state
    // WHEN: asked whether the link timer should run
    // THEN: only the states where we expect data and have none are pending.
    // stalled matters most: out-of-range TCP hangs without ever firing onerror,
    // so reconnecting is never reached and the chip would sit on STALLED forever.
    const pending = STATES.filter((state) => isLinkPending(state));
    expect(pending).toEqual(['connecting', 'awaitingHello', 'stalled', 'reconnecting']);
  });
});
