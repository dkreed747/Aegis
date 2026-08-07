import { render, screen } from '@testing-library/react';

import { CommsBanner } from '@/components/common/CommsBanner';
import { useStore } from '@/store';

describe('CommsBanner', () => {
  beforeEach(() => {
    vi.useFakeTimers();
    vi.setSystemTime(new Date('2026-08-07T12:00:00Z'));
  });

  afterEach(() => {
    vi.useRealTimers();
    useStore.setState({ connState: 'idle', offlineSinceMs: null, lastContactMs: null });
  });

  it('renders nothing while the link is up', () => {
    // GIVEN: a live connection
    useStore.setState({ connState: 'live', offlineSinceMs: null, lastContactMs: null });

    // WHEN: the banner renders
    const { container } = render(<CommsBanner />);

    // THEN: nothing is shown
    expect(container).toBeEmptyDOMElement();
  });

  it('states the outage duration and how old the displayed data is', () => {
    // GIVEN: the link declared down 90 s ago, last data 105 s ago
    const nowMs = Date.now();
    useStore.setState({
      connState: 'offline',
      offlineSinceMs: nowMs - 90_000,
      lastContactMs: nowMs - 105_000,
    });

    // WHEN: the banner renders
    render(<CommsBanner />);

    // THEN: both durations are stated, and the values are labelled as last-received
    expect(screen.getByTestId('comms-banner')).toBeInTheDocument();
    expect(screen.getByText('NO COMMS')).toBeInTheDocument();
    expect(screen.getByText('link down T+01:30')).toBeInTheDocument();
    expect(screen.getByText('last contact 01:45 ago')).toBeInTheDocument();
    expect(screen.getByText('Displayed values are the last received.')).toBeInTheDocument();
  });

  it('says so plainly when no data ever arrived this session', () => {
    // GIVEN: an outage with no prior contact
    useStore.setState({
      connState: 'offline',
      offlineSinceMs: Date.now(),
      lastContactMs: null,
    });

    // WHEN: the banner renders
    render(<CommsBanner />);

    // THEN: it does not imply data was once flowing
    expect(screen.getByText('no data this session')).toBeInTheDocument();
  });

  it('is an assertive alert rather than a dismissable status', () => {
    // GIVEN: an active outage
    useStore.setState({ connState: 'offline', offlineSinceMs: Date.now(), lastContactMs: null });

    // WHEN: the banner renders
    render(<CommsBanner />);

    // THEN: it carries role=alert, so it is announced and never auto-dismissed
    expect(screen.getByRole('alert')).toHaveAttribute('data-testid', 'comms-banner');
  });
});
