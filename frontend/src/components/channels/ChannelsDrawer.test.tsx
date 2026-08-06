import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import { BottomBar } from '@/components/timeline/BottomBar';
import { useStore } from '@/store';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import { parseHello } from '@/transport/wire';
import type { ConfigDoc, HelloRaw } from '@/transport/wire';
import { MockUPlot } from '../../../tests/setup/uplot-mock';

const HELLO: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000000,
  snapshotSeq: 1,
  tickHz: 10,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon'],
  channelOrder: ['roll', 'pitch', 'depth'],
};

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 10, heartbeatMs: 10000, maxSessions: 4 },
  channels: [
    { i: 0, id: 'roll', label: 'Roll', unit: 'deg', precision: 2 },
    { i: 1, id: 'pitch', label: 'Pitch', unit: 'deg', precision: 2 },
    { i: 2, id: 'depth', label: 'Depth', unit: 'm', precision: 1 },
  ],
};

let tickT = 1000;

function pushTick(): void {
  tickT += 100;
  telemetryBus.pushTick({ v: 1, t: tickT, seq: tickT, p: null, c: [1.5, -2.5, 7.5] });
}

// The bus notifies through the shared raf gate: wait out the 100 ms window, then one frame.
async function flushGate(): Promise<void> {
  await act(async () => {
    await new Promise((resolve) => {
      setTimeout(resolve, 120);
    });
    await new Promise((resolve) => {
      requestAnimationFrame(() => {
        resolve(undefined);
      });
    });
  });
}

function totalSetDataCalls(): number {
  return MockUPlot.instances.reduce((sum, plot) => sum + plot.setDataCalls.length, 0);
}

function setDocumentHidden(hidden: boolean): void {
  Object.defineProperty(document, 'hidden', { configurable: true, get: () => hidden });
}

describe('ChannelsDrawer', () => {
  beforeEach(() => {
    MockUPlot.instances.length = 0;
    const hello = parseHello(HELLO);
    telemetryBus.bind(hello.poseIndex, hello.channelOrder);
    telemetryBus.clear();
    useStore.setState({
      hello,
      config: CONFIG,
      drawerOpen: false,
      chan: { roll: true, pitch: true, depth: true },
    });
  });

  afterEach(() => {
    setDocumentHidden(false);
  });

  it('does zero plot work while the drawer is closed', async () => {
    // GIVEN: the bottom bar with the drawer closed
    render(<BottomBar />);

    // WHEN: ticks arrive and the raf gate runs
    pushTick();
    await flushGate();

    // THEN: no uPlot instance exists and no setData ran
    expect(MockUPlot.instances).toHaveLength(0);
    expect(totalSetDataCalls()).toBe(0);
  });

  it('opens from the Channels button and feeds every active lane per gated frame', async () => {
    // GIVEN: the bottom bar and a tick already in the rings
    render(<BottomBar />);
    pushTick();

    // WHEN: the Channels button opens the drawer
    await userEvent.click(screen.getByRole('button', { name: /Channels/ }));

    // THEN: the three default lanes exist and were seeded on registration
    // (the pending gate notify may also have fired during the click)
    expect(MockUPlot.instances).toHaveLength(3);
    const seeded = totalSetDataCalls();
    expect(seeded).toBeGreaterThanOrEqual(3);

    // WHEN: another tick flows through the gate
    pushTick();
    await flushGate();

    // THEN: each lane got setData(data, false) plus an x setScale for the single redraw
    expect(totalSetDataCalls()).toBe(seeded + 3);
    for (const plot of MockUPlot.instances) {
      const lastCall = plot.setDataCalls[plot.setDataCalls.length - 1];
      expect(lastCall?.[1]).toBe(false);
      const lastScale = plot.setScaleCalls[plot.setScaleCalls.length - 1];
      expect(lastScale?.[0]).toBe('x');
    }
  });

  it('skips the feed while the document is hidden', async () => {
    // GIVEN: an open drawer that has already been fed
    useStore.setState({ drawerOpen: true });
    render(<BottomBar />);
    pushTick();
    await flushGate();
    const before = totalSetDataCalls();

    // WHEN: the document is hidden and more ticks arrive
    setDocumentHidden(true);
    pushTick();
    await flushGate();

    // THEN: no further setData calls happened
    expect(totalSetDataCalls()).toBe(before);
  });

  it('destroys a lane when its chip is toggled off', async () => {
    // GIVEN: an open drawer with three lanes
    useStore.setState({ drawerOpen: true });
    render(<BottomBar />);
    expect(MockUPlot.instances).toHaveLength(3);

    // WHEN: the depth chip is toggled off
    await userEvent.click(screen.getByRole('button', { name: 'Depth' }));

    // THEN: only two lanes remain live and the removed plot was destroyed
    expect(MockUPlot.instances.filter((plot) => !plot.destroyed)).toHaveLength(2);
    expect(MockUPlot.instances.some((plot) => plot.destroyed)).toBe(true);
  });
});
