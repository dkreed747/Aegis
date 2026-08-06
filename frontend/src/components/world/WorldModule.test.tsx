import { fireEvent, render, screen } from '@testing-library/react';

import { resetWorldForTests } from '@/components/world/worldController';
import { WorldModule } from '@/components/world/WorldModule';
import { MODULES } from '@/registry/modules';
import { useStore } from '@/store';

import { resetOrbitControlsMock } from '../../../tests/setup/orbit-controls-mock';
import { resetThreeMock } from '../../../tests/setup/three-mock';

describe('WorldModule', () => {
  beforeEach(() => {
    resetWorldForTests();
    resetThreeMock();
    resetOrbitControlsMock();
    useStore.setState({ theme: 'dark', worldExpanded: false });
  });

  afterEach(() => {
    resetWorldForTests();
  });

  it('is registered between TELEMETRY and OBJECTIVE with no collapsed summary', () => {
    // GIVEN: the ordered module registry
    const keys = MODULES.map((m) => m.key);

    // THEN: world sits right after telemetry and before objective
    expect(keys.indexOf('world')).toBe(keys.indexOf('telemetry') + 1);
    expect(keys.indexOf('world')).toBeLessThan(keys.indexOf('objective'));

    // THEN: it is open by default, titled per design, and has no summary
    const world = MODULES.find((m) => m.key === 'world');
    expect(world?.title).toBe('WORLD VIEW · 3D');
    expect(world?.defaultOpen).toBe(true);
    expect(world?.computeSummary()).toBe('');
  });

  it('expands the world view from the card button', () => {
    // GIVEN: the card body with its inset viewport
    render(<WorldModule />);
    expect(screen.getByTestId('world-host-card')).toBeInTheDocument();

    // WHEN: the expand button is clicked
    fireEvent.click(screen.getByTitle('Expand 3D view'));

    // THEN: the store requests the expanded overlay
    expect(useStore.getState().worldExpanded).toBe(true);
  });
});
