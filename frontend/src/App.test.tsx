import { render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import App from '@/App';
import { useStore } from '@/store';

const CONFIG = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 20, heartbeatMs: 10000, maxSessions: 32 },
  channels: [],
};

function jsonResponse(body: unknown): Response {
  return new Response(JSON.stringify(body), {
    status: 200,
    headers: { 'Content-Type': 'application/json' },
  });
}

describe('App', () => {
  beforeEach(() => {
    useStore.setState({ theme: 'dark', popover: null, toast: null, config: null });
    vi.stubGlobal(
      'fetch',
      vi.fn((input: string | URL) => {
        const url = String(input);
        if (url.endsWith('/api/v1/config')) {
          return Promise.resolve(jsonResponse(CONFIG));
        }
        if (url.endsWith('/api/v1/vehicles')) {
          return Promise.resolve(jsonResponse({ v: 1, vehicles: [] }));
        }
        return Promise.resolve(new Response('{}', { status: 404 }));
      }),
    );
  });

  afterEach(() => {
    vi.unstubAllGlobals();
  });

  it('renders the frame: wordmark, mode switch, connection chip and channels button', async () => {
    // GIVEN: a backend answering config and an empty vehicle list
    // WHEN: the app renders and boot fetches settle
    render(<App />);
    await waitFor(() => {
      expect(useStore.getState().config).not.toBeNull();
    });

    // THEN: the header frame, mode switch, connecting chip and bottom bar are present
    expect(screen.getByText('AEGIS')).toBeInTheDocument();
    expect(screen.getByText('No vehicle')).toBeInTheDocument();
    expect(screen.getByRole('button', { name: 'LIVE' })).toBeInTheDocument();
    expect(screen.getByRole('button', { name: 'REPLAY' })).toBeInTheDocument();
    expect(screen.getByText('CONNECTING…')).toBeInTheDocument();
    expect(screen.getByRole('button', { name: /Channels/ })).toBeInTheDocument();
    expect(screen.getByText('TELEMETRY')).toBeInTheDocument();
  });

  it('flips the document theme when the toggle is clicked', async () => {
    // GIVEN: the app rendered in the default dark theme
    render(<App />);
    await waitFor(() => {
      expect(useStore.getState().config).not.toBeNull();
    });
    expect(document.documentElement.dataset.theme).toBe('dark');

    // WHEN: the theme toggle is clicked
    await userEvent.click(screen.getByRole('button', { name: 'Toggle theme' }));

    // THEN: the root data-theme attribute flips to light
    expect(document.documentElement.dataset.theme).toBe('light');

    // WHEN: clicked again
    await userEvent.click(screen.getByRole('button', { name: 'Toggle theme' }));

    // THEN: it flips back to dark
    expect(document.documentElement.dataset.theme).toBe('dark');
  });
});
