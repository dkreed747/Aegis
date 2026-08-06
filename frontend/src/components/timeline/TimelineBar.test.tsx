import { act, fireEvent, render, screen } from '@testing-library/react';

import { TimelineBar } from '@/components/timeline/TimelineBar';
import { useStore } from '@/store';

function fakeRect(left: number, width: number): DOMRect {
  return {
    left,
    width,
    top: 0,
    bottom: 14,
    right: left + width,
    height: 14,
    x: left,
    y: 0,
    toJSON: () => ({}),
  };
}

describe('TimelineBar', () => {
  beforeEach(() => {
    useStore.setState({
      mode: 'live',
      connState: 'live',
      replayAvailable: false,
      playPct: 0,
      playing: false,
      toast: null,
    });
  });

  it('shows the exact toast and refuses to scrub in LIVE mode', () => {
    // GIVEN: the timeline in LIVE mode
    render(<TimelineBar />);
    const track = screen.getByRole('slider', { name: 'Timeline' });
    vi.spyOn(track, 'getBoundingClientRect').mockReturnValue(fakeRect(0, 200));

    // WHEN: the user presses down on the track and drags
    fireEvent.mouseDown(track, { clientX: 100 });
    fireEvent.mouseMove(document, { clientX: 180 });

    // THEN: the toast appears and playPct never moves
    expect(useStore.getState().toast?.text).toBe('Switch to REPLAY to scrub the timeline');
    expect(useStore.getState().playPct).toBe(0);
    expect(track).toHaveAttribute('aria-disabled', 'true');
  });

  it('scrubs in REPLAY with the rect captured at mousedown, clamped, until mouseup detaches', () => {
    // GIVEN: the timeline in REPLAY mode over a 200px track starting at x=100
    useStore.setState({ mode: 'replay' });
    render(<TimelineBar />);
    const track = screen.getByRole('slider', { name: 'Timeline' });
    const rectSpy = vi.spyOn(track, 'getBoundingClientRect').mockReturnValue(fakeRect(100, 200));

    // WHEN: the user presses down at x=150
    fireEvent.mouseDown(track, { clientX: 150 });

    // THEN: playPct is the linear percentage and the slider is enabled
    expect(useStore.getState().playPct).toBe(25);
    expect(track).toHaveAttribute('aria-disabled', 'false');

    // WHEN: the rect changes after mousedown and the drag continues on the document
    rectSpy.mockReturnValue(fakeRect(0, 100));
    fireEvent.mouseMove(document, { clientX: 200 });

    // THEN: the pct is computed from the rect captured at mousedown
    expect(useStore.getState().playPct).toBe(50);

    // WHEN: the drag leaves the track bounds on both sides
    fireEvent.mouseMove(document, { clientX: 900 });
    expect(useStore.getState().playPct).toBe(100);
    fireEvent.mouseMove(document, { clientX: -50 });
    expect(useStore.getState().playPct).toBe(0);

    // WHEN: mouseup releases and a later move happens
    fireEvent.mouseMove(document, { clientX: 150 });
    fireEvent.mouseUp(document);
    fireEvent.mouseMove(document, { clientX: 300 });

    // THEN: the listeners were detached at mouseup and the last drag value sticks
    expect(useStore.getState().playPct).toBe(25);
  });

  it('skips ±5 percent from the keyboard in REPLAY only', () => {
    // GIVEN: the timeline in REPLAY at 3 percent
    useStore.setState({ mode: 'replay', playPct: 3 });
    render(<TimelineBar />);
    const track = screen.getByRole('slider', { name: 'Timeline' });

    // WHEN: ArrowLeft is pressed
    fireEvent.keyDown(track, { key: 'ArrowLeft' });

    // THEN: the position clamps at 0
    expect(useStore.getState().playPct).toBe(0);

    // WHEN: ArrowRight is pressed
    fireEvent.keyDown(track, { key: 'ArrowRight' });

    // THEN: the position moves +5
    expect(useStore.getState().playPct).toBe(5);

    // WHEN: back in LIVE mode a key is pressed
    act(() => {
      useStore.setState({ mode: 'live' });
    });
    fireEvent.keyDown(track, { key: 'ArrowRight' });

    // THEN: nothing changes
    expect(useStore.getState().playPct).toBe(5);
  });

  it('renders the empty-state label in REPLAY without recordings and never in LIVE', () => {
    // GIVEN: REPLAY mode with no recordings
    useStore.setState({ mode: 'replay', replayAvailable: false });
    const { rerender } = render(<TimelineBar />);

    // THEN: the centered empty label shows and no fill/playhead exists
    expect(screen.getByText('No recordings available')).toBeInTheDocument();

    // WHEN: switching to LIVE
    useStore.setState({ mode: 'live' });
    rerender(<TimelineBar />);

    // THEN: the label is gone
    expect(screen.queryByText('No recordings available')).not.toBeInTheDocument();
  });
});
