import { render, screen } from '@testing-library/react';

import { BottomBar } from '@/components/timeline/BottomBar';
import { useStore } from '@/store';

describe('BottomBar', () => {
  beforeEach(() => {
    useStore.setState({
      mode: 'live',
      connState: 'live',
      sessionStartMs: null,
      replayAvailable: false,
      drawerOpen: false,
      playPct: 0,
      playing: false,
    });
  });

  it('shows the session-start UTC label and the LIVE chip in LIVE mode', () => {
    // GIVEN: a live session that started at 12:58:00Z
    useStore.setState({ sessionStartMs: Date.UTC(2023, 10, 14, 12, 58, 0) });
    render(<BottomBar />);

    // THEN: the left label is the formatted session start and the chip reads LIVE
    expect(screen.getByText('12:58:00Z')).toBeInTheDocument();
    expect(screen.getByText('LIVE')).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Play' })).not.toBeInTheDocument();
  });

  it('shows an em dash before the first hello of a session', () => {
    // GIVEN: live mode with no session start yet
    render(<BottomBar />);

    // THEN: the left label is an em dash
    expect(screen.getAllByText('—').length).toBeGreaterThanOrEqual(1);
  });

  it('swaps to transport buttons, em-dash labels and the empty track in REPLAY', () => {
    // GIVEN: replay mode with no recordings
    useStore.setState({ mode: 'replay', sessionStartMs: Date.UTC(2023, 10, 14, 12, 58, 0) });
    render(<BottomBar />);

    // THEN: the three 24px transport buttons replace the LIVE chip
    expect(screen.getByRole('button', { name: 'Skip back' })).toBeDisabled();
    expect(screen.getByRole('button', { name: 'Play' })).toBeDisabled();
    expect(screen.getByRole('button', { name: 'Skip forward' })).toBeDisabled();
    expect(screen.queryByText('LIVE')).not.toBeInTheDocument();

    // THEN: both time labels are em dashes despite a known session start
    expect(screen.getAllByText('—')).toHaveLength(2);
    expect(screen.queryByText('12:58:00Z')).not.toBeInTheDocument();

    // THEN: the track shows the centered empty-state label
    expect(screen.getByText('No recordings available')).toBeInTheDocument();
  });
});
