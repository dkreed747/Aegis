import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import { OverlaysPopover } from '@/components/map/OverlaysPopover';
import { useStore } from '@/store';
import { seedOverlays } from '@/store/overlaysSlice';

function setNavigatorOnLine(value: boolean): void {
  Object.defineProperty(window.navigator, 'onLine', { value, configurable: true });
}

describe('OverlaysPopover', () => {
  beforeEach(() => {
    setNavigatorOnLine(true);
    useStore.setState({ overlays: seedOverlays(), popover: 'layers', toast: null });
  });

  it('renders the built-in rows with source lines, badges and no remove buttons', () => {
    // GIVEN: the seeded rows
    // WHEN: the popover renders
    render(<OverlaysPopover />);

    // THEN: header and online indicator show
    expect(screen.getByText('MAP OVERLAYS')).toBeInTheDocument();
    expect(screen.getByText('online')).toBeInTheDocument();

    // THEN: each built-in row shows its name, source line and badge
    expect(screen.getByText('Site survey')).toBeInTheDocument();
    expect(screen.getByText('site_survey_2026-07.tif · GeoTIFF · demo')).toBeInTheDocument();
    expect(screen.getByText('bathy_erie_2m.tif · GeoTIFF · demo')).toBeInTheDocument();
    expect(screen.getByText('NOAA ENC · tile service')).toBeInTheDocument();
    expect(screen.getAllByText('LOCAL')).toHaveLength(2);
    expect(screen.getByText('ONLINE')).toBeInTheDocument();

    // THEN: built-ins are not removable
    expect(screen.queryByTitle('Remove overlay')).toBeNull();

    // THEN: the footer offers the add link and the drop hint
    expect(screen.getByText('Add tile service')).toBeInTheDocument();
    expect(screen.getByText('or drop a .tif / .geotiff on the map')).toBeInTheDocument();
  });

  it('toggles a row when clicked', async () => {
    // GIVEN: the rendered popover
    render(<OverlaysPopover />);

    // WHEN: clicking the Bathymetry row
    await userEvent.click(screen.getByTestId('overlay-bathy'));

    // THEN: the row turns on
    expect(useStore.getState().overlays.find((row) => row.id === 'bathy')?.on).toBe(true);
  });

  it('disables ONLINE rows and flips the indicator while offline', async () => {
    // GIVEN: the rendered popover in online state
    render(<OverlaysPopover />);

    // WHEN: the browser goes offline
    act(() => {
      setNavigatorOnLine(false);
      window.dispatchEvent(new Event('offline'));
    });

    // THEN: the indicator flips to gray offline
    expect(screen.getByText('offline')).toBeInTheDocument();
    expect(screen.queryByText('online')).toBeNull();

    // THEN: the ONLINE row is disabled and refuses to toggle
    const encRow = screen.getByTestId('overlay-enc');
    expect(encRow).toHaveAttribute('aria-disabled', 'true');
    await userEvent.click(encRow);
    expect(useStore.getState().overlays.find((row) => row.id === 'enc')?.on).toBe(false);

    // THEN: LOCAL rows still toggle
    await userEvent.click(screen.getByTestId('overlay-bathy'));
    expect(useStore.getState().overlays.find((row) => row.id === 'bathy')?.on).toBe(true);

    // WHEN: connectivity returns
    act(() => {
      setNavigatorOnLine(true);
      window.dispatchEvent(new Event('online'));
    });

    // THEN: the indicator recovers
    expect(screen.getByText('online')).toBeInTheDocument();
  });

  it('shows a remove button only on user-added rows and removes on click', async () => {
    // GIVEN: a custom service row on top of the seeds
    useStore.getState().addServiceOverlay({
      name: 'tiles.example.com',
      url: 'https://tiles.example.com/{z}/{x}/{y}.png',
      auth: '',
    });
    render(<OverlaysPopover />);

    // WHEN: clicking its remove button
    const removeButtons = screen.getAllByTitle('Remove overlay');
    expect(removeButtons).toHaveLength(1);
    await userEvent.click(removeButtons[0] as HTMLElement);

    // THEN: the custom row is gone, the seeds remain
    expect(screen.queryByText('tiles.example.com')).toBeNull();
    expect(useStore.getState().overlays).toHaveLength(3);
  });

  it('refuses to add a service without a URL', async () => {
    // GIVEN: the opened add form
    render(<OverlaysPopover />);
    await userEvent.click(screen.getByText('Add tile service'));

    // WHEN: submitting with an empty URL
    await userEvent.click(screen.getByText('Add'));

    // THEN: the exact toast fires and the form stays open
    expect(useStore.getState().toast?.text).toBe('Enter a tile URL template first');
    expect(screen.getByLabelText('Tile URL template')).toBeInTheDocument();
    expect(useStore.getState().overlays).toHaveLength(3);
  });

  it('adds a hostname-named ONLINE service and resets the form', async () => {
    // GIVEN: the opened add form
    render(<OverlaysPopover />);
    await userEvent.click(screen.getByText('Add tile service'));

    // WHEN: entering a URL plus auth and submitting
    await userEvent.type(
      screen.getByLabelText('Tile URL template'),
      'https://tiles.example.com/wms',
    );
    await userEvent.type(screen.getByLabelText('Auth token / credentials (optional)'), 'key=abc');
    await userEvent.click(screen.getByText('Add'));

    // THEN: the row is named after the hostname, ONLINE and enabled
    const row = useStore.getState().overlays.find((r) => r.removable);
    expect(row).toMatchObject({
      name: 'tiles.example.com',
      badge: 'ONLINE',
      on: true,
      url: 'https://tiles.example.com/wms',
      auth: 'key=abc',
    });

    // THEN: the form closed and cleared back to the add link
    expect(screen.queryByLabelText('Tile URL template')).toBeNull();
    expect(screen.getByText('Add tile service')).toBeInTheDocument();
  });
});
