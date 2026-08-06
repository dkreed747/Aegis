import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import { ChannelChips } from '@/components/channels/ChannelChips';
import { useStore } from '@/store';
import { parseHello } from '@/transport/wire';
import type { ConfigDoc, HelloRaw } from '@/transport/wire';

const HELLO: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000000,
  snapshotSeq: 1,
  tickHz: 10,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon'],
  channelOrder: ['roll', 'pitch', 'mystery'],
};

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 10, heartbeatMs: 10000, maxSessions: 4 },
  channels: [
    { i: 0, id: 'roll', label: 'Roll', unit: 'deg', precision: 2 },
    { i: 1, id: 'pitch', label: 'Pitch', unit: 'deg', precision: 2 },
  ],
};

describe('ChannelChips', () => {
  beforeEach(() => {
    useStore.setState({
      hello: parseHello(HELLO),
      config: CONFIG,
      chan: { roll: true, pitch: false, mystery: false },
    });
  });

  it('renders one chip per channelOrder entry with config labels and a raw-id fallback', () => {
    // GIVEN: a hello whose channelOrder includes an id missing from config.channels
    // WHEN: the chip row renders
    render(<ChannelChips />);

    // THEN: config-known channels use their labels and the unknown id fails open as a chip
    const chips = screen.getAllByRole('button');
    expect(chips).toHaveLength(3);
    expect(chips[0]).toHaveTextContent('Roll');
    expect(chips[1]).toHaveTextContent('Pitch');
    expect(chips[2]).toHaveTextContent('mystery');
  });

  it('shows the channel color on active swatches and the fallback color for unknown ids', async () => {
    // GIVEN: roll active and the unknown channel toggled active
    render(<ChannelChips />);
    await userEvent.click(screen.getByText('mystery'));

    // THEN: roll's swatch uses its trace color and mystery's uses the fallback #9aa0a8
    const swatchOf = (label: string): HTMLElement => {
      const swatch = screen.getByText(label).querySelector('span');
      if (swatch === null) {
        throw new Error(`no swatch inside chip ${label}`);
      }
      return swatch;
    };
    expect(swatchOf('Roll')).toHaveStyle({ background: '#31c46c' });
    expect(swatchOf('mystery')).toHaveStyle({ background: '#9aa0a8' });
  });

  it('persists a chip toggle into the store and localStorage', async () => {
    // GIVEN: pitch starts inactive
    render(<ChannelChips />);
    expect(useStore.getState().chan['pitch']).toBe(false);

    // WHEN: the pitch chip is clicked
    await userEvent.click(screen.getByText('Pitch'));

    // THEN: the toggle lands in the store and in the persisted aegis-ui blob
    expect(useStore.getState().chan['pitch']).toBe(true);
    const persistedRaw = window.localStorage.getItem('aegis-ui');
    expect(persistedRaw).not.toBeNull();
    const persisted = JSON.parse(persistedRaw ?? '{}') as {
      state: { chan: Record<string, boolean> };
    };
    expect(persisted.state.chan['pitch']).toBe(true);
  });
});
