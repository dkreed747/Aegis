import { StrictMode } from 'react';

import { render } from '@testing-library/react';

import { resetWorldForTests } from '@/components/world/worldController';
import { WorldSceneHost } from '@/components/world/WorldSceneHost';
import { useStore } from '@/store';

import { resetOrbitControlsMock } from '../../../tests/setup/orbit-controls-mock';
import { MockWebGLRenderer, resetThreeMock } from '../../../tests/setup/three-mock';

function flushDeferredTeardown(): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, 5));
}

describe('WorldSceneHost', () => {
  beforeEach(() => {
    resetWorldForTests();
    resetThreeMock();
    resetOrbitControlsMock();
    useStore.setState({ theme: 'dark', worldExpanded: false });
  });

  afterEach(() => {
    resetWorldForTests();
  });

  it('creates a single WebGL context under StrictMode', async () => {
    // GIVEN/WHEN: the card host mounts under StrictMode (mount, unmount, remount)
    const view = render(
      <StrictMode>
        <WorldSceneHost slot="card" />
      </StrictMode>,
    );
    await flushDeferredTeardown();

    // THEN: exactly one renderer was ever constructed and its canvas is live
    expect(MockWebGLRenderer.instances).toHaveLength(1);
    const renderer = MockWebGLRenderer.instances[0] as MockWebGLRenderer;
    expect(renderer.disposed).toBe(false);
    expect(renderer.domElement.parentElement).toBe(view.getByTestId('world-host-card'));
  });

  it('reparents the same canvas between the card and expanded hosts', async () => {
    // GIVEN: the card host owns the canvas
    const card = render(<WorldSceneHost slot="card" />);
    const renderer = MockWebGLRenderer.instances[0] as MockWebGLRenderer;
    const canvas = renderer.domElement;
    expect(canvas.parentElement).toBe(card.getByTestId('world-host-card'));

    // WHEN: the expanded host mounts
    const expanded = render(<WorldSceneHost slot="expanded" />);

    // THEN: the very same canvas moved, with no second construction
    expect(MockWebGLRenderer.instances).toHaveLength(1);
    expect(canvas.parentElement).toBe(expanded.getByTestId('world-host-expanded'));

    // WHEN: the expanded host unmounts
    expanded.unmount();
    await flushDeferredTeardown();

    // THEN: the canvas returns to the card without a dispose
    expect(canvas.parentElement).toBe(card.getByTestId('world-host-card'));
    expect(renderer.disposed).toBe(false);
    expect(MockWebGLRenderer.instances).toHaveLength(1);
  });

  it('disposes only when the module is closed and the view is not expanded', async () => {
    // GIVEN: both hosts are mounted
    const card = render(<WorldSceneHost slot="card" />);
    const expanded = render(<WorldSceneHost slot="expanded" />);
    const renderer = MockWebGLRenderer.instances[0] as MockWebGLRenderer;

    // WHEN: the module card closes while the expanded view stays open
    card.unmount();
    await flushDeferredTeardown();

    // THEN: the scene survives
    expect(renderer.disposed).toBe(false);

    // WHEN: the expanded view closes too
    expanded.unmount();
    await flushDeferredTeardown();

    // THEN: the full teardown ran exactly once
    expect(renderer.disposed).toBe(true);
    expect(renderer.contextLost).toBe(true);
    expect(MockWebGLRenderer.instances).toHaveLength(1);
  });
});
