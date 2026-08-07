import { render, screen } from '@testing-library/react';

import { LiveChip } from '@/components/timeline/LiveChip';
import { useStore } from '@/store';

describe('LiveChip', () => {
  afterEach(() => {
    vi.useRealTimers();
    useStore.setState({ offlineSinceMs: null });
  });

  it('reads LIVE while ticks are flowing', () => {
    // GIVEN: a live connection
    // WHEN: the chip renders
    render(<LiveChip connState="live" />);

    // THEN: it reads LIVE
    expect(screen.getByText('LIVE')).toBeInTheDocument();
  });

  it('reads STALLED when ticks stop but the link is still up', () => {
    // GIVEN: a stalled connection
    // WHEN: the chip renders
    render(<LiveChip connState="stalled" />);

    // THEN: it reads STALLED
    expect(screen.getByText('STALLED')).toBeInTheDocument();
  });

  it('reads NO COMMS with elapsed time instead of CONNECTING once offline', () => {
    // GIVEN: a link declared down 125 s ago
    vi.useFakeTimers();
    vi.setSystemTime(new Date('2026-08-07T12:00:00Z'));
    useStore.setState({ offlineSinceMs: Date.now() - 125_000 });

    // WHEN: the chip renders
    render(<LiveChip connState="offline" />);

    // THEN: it names the condition and how long it has held, never CONNECTING
    expect(screen.getByTestId('live-chip-offline')).toBeInTheDocument();
    expect(screen.getByText('NO COMMS')).toBeInTheDocument();
    expect(screen.getByText('T+02:05')).toBeInTheDocument();
    expect(screen.queryByText('CONNECTING…')).toBeNull();
  });

  it('still reads CONNECTING during the initial attempt', () => {
    // GIVEN: a connection that has not yet opened or timed out
    // WHEN: the chip renders
    render(<LiveChip connState="connecting" />);

    // THEN: CONNECTING is retained for the genuinely-connecting case
    expect(screen.getByText('CONNECTING…')).toBeInTheDocument();
  });
});
