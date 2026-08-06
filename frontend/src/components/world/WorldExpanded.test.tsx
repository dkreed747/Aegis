import { fireEvent, render, screen } from '@testing-library/react';

import { GlobalHotkeys } from '@/components/common/GlobalHotkeys';
import { WorldExpanded } from '@/components/world/WorldExpanded';
import { resetWorldForTests } from '@/components/world/worldController';
import { useStore } from '@/store';

import { resetOrbitControlsMock } from '../../../tests/setup/orbit-controls-mock';
import { resetThreeMock } from '../../../tests/setup/three-mock';

describe('WorldExpanded', () => {
  beforeEach(() => {
    resetWorldForTests();
    resetThreeMock();
    resetOrbitControlsMock();
    useStore.setState({ theme: 'dark', worldExpanded: true, popover: null });
  });

  afterEach(() => {
    resetWorldForTests();
  });

  it('renders the header row and hosts the scene', () => {
    // GIVEN: the expanded world view is open
    // WHEN: it renders
    render(<WorldExpanded />);

    // THEN: title, orbit hint, close button and the scene host are present
    expect(screen.getByText('WORLD VIEW · 3D')).toBeInTheDocument();
    expect(screen.getByText('drag to orbit · scroll to zoom')).toBeInTheDocument();
    expect(screen.getByTitle('Close')).toBeInTheDocument();
    expect(screen.getByTestId('world-host-expanded')).toBeInTheDocument();
  });

  it('closes from the close button', () => {
    // GIVEN: the expanded world view is open
    render(<WorldExpanded />);

    // WHEN: the close button is clicked
    fireEvent.click(screen.getByTitle('Close'));

    // THEN: the store flag clears
    expect(useStore.getState().worldExpanded).toBe(false);
  });

  it('Escape closes the expanded view before popovers', () => {
    // GIVEN: the expanded view is open while a popover is showing
    useStore.setState({ worldExpanded: true, popover: 'veh' });
    render(<GlobalHotkeys />);

    // WHEN: Escape is pressed once
    fireEvent.keyDown(document, { key: 'Escape' });

    // THEN: only the world view closed
    expect(useStore.getState().worldExpanded).toBe(false);
    expect(useStore.getState().popover).toBe('veh');

    // WHEN: Escape is pressed again
    fireEvent.keyDown(document, { key: 'Escape' });

    // THEN: the popover closes
    expect(useStore.getState().popover).toBeNull();
  });
});
