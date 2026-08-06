import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import { TransportButtons } from '@/components/timeline/TransportButtons';
import { useStore } from '@/store';

describe('TransportButtons', () => {
  beforeEach(() => {
    useStore.setState({ mode: 'replay', replayAvailable: false, playPct: 0, playing: false });
  });

  it('disables all three buttons while no recordings are available', () => {
    // GIVEN: replay with no recordings
    render(<TransportButtons />);

    // THEN: every transport button is disabled
    expect(screen.getByRole('button', { name: 'Skip back' })).toBeDisabled();
    expect(screen.getByRole('button', { name: 'Play' })).toBeDisabled();
    expect(screen.getByRole('button', { name: 'Skip forward' })).toBeDisabled();
  });

  it('skips forward +5 percent and clamps at 100', async () => {
    // GIVEN: recordings available near the end of the range
    useStore.setState({ replayAvailable: true, playPct: 97 });
    render(<TransportButtons />);

    // WHEN: skip forward is clicked twice
    await userEvent.click(screen.getByRole('button', { name: 'Skip forward' }));
    expect(useStore.getState().playPct).toBe(100);
    await userEvent.click(screen.getByRole('button', { name: 'Skip forward' }));

    // THEN: the position clamps at 100
    expect(useStore.getState().playPct).toBe(100);
  });

  it('skips back -5 percent and clamps at 0', async () => {
    // GIVEN: recordings available near the start of the range
    useStore.setState({ replayAvailable: true, playPct: 3 });
    render(<TransportButtons />);

    // WHEN: skip back is clicked twice
    await userEvent.click(screen.getByRole('button', { name: 'Skip back' }));
    expect(useStore.getState().playPct).toBe(0);
    await userEvent.click(screen.getByRole('button', { name: 'Skip back' }));

    // THEN: the position clamps at 0
    expect(useStore.getState().playPct).toBe(0);
  });

  it('toggles the playing flag and swaps the play icon to pause', async () => {
    // GIVEN: recordings available and playback stopped
    useStore.setState({ replayAvailable: true });
    render(<TransportButtons />);

    // WHEN: play is clicked
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));

    // THEN: playback state flips and the button becomes Pause
    expect(useStore.getState().playing).toBe(true);
    expect(screen.getByRole('button', { name: 'Pause' })).toBeInTheDocument();

    // WHEN: pause is clicked
    await userEvent.click(screen.getByRole('button', { name: 'Pause' }));

    // THEN: playback stops again
    expect(useStore.getState().playing).toBe(false);
  });
});
