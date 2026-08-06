import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import App from '@/App';
import { useStore } from '@/store';

describe('App', () => {
  beforeEach(() => {
    useStore.setState({ theme: 'dark' });
  });

  it('renders the AEGIS wordmark', () => {
    // GIVEN: the app frame
    // WHEN: rendered
    // THEN: the wordmark is present
    render(<App />);
    expect(screen.getByText('AEGIS')).toBeInTheDocument();
  });

  it('flips the document theme when the toggle is clicked', async () => {
    // GIVEN: the app rendered in the default dark theme
    render(<App />);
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
