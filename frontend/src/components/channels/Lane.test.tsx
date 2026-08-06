import { render, screen } from '@testing-library/react';

import { Lane } from '@/components/channels/Lane';
import { useStore } from '@/store';
import { TelemetryBus } from '@/telemetry/TelemetryBus';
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
  channelOrder: ['roll', 'sog'],
};

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 10, heartbeatMs: 10000, maxSessions: 4 },
  channels: [
    { i: 0, id: 'roll', label: 'Roll', unit: 'deg', precision: 2 },
    { i: 1, id: 'sog', label: 'Speed over ground', unit: 'm/s', precision: 2 },
  ],
};

function makeBus(c: (number | null)[]): TelemetryBus {
  const bus = new TelemetryBus();
  const hello = parseHello(HELLO);
  bus.bind(hello.poseIndex, hello.channelOrder);
  bus.pushTick({ v: 1, t: 1000, seq: 1, p: null, c });
  return bus;
}

describe('Lane', () => {
  beforeEach(() => {
    MockUPlot.instances.length = 0;
    useStore.setState({ config: CONFIG, theme: 'dark' });
  });

  it('renders the uppercased label and a degree value with no space', () => {
    // GIVEN: a bus holding roll = -0.061 deg
    const bus = makeBus([-0.061, 0.223]);

    // WHEN: the roll lane renders
    render(<Lane id="roll" registerPlot={() => {}} bus={bus} />);

    // THEN: the header shows ROLL and -0.06° per fmtChannelValue
    expect(screen.getByText('ROLL')).toBeInTheDocument();
    expect(screen.getByText('-0.06°')).toBeInTheDocument();
  });

  it('renders m/s values with a space and registers its uPlot instance', () => {
    // GIVEN: a bus holding sog = 0.223 m/s
    const bus = makeBus([-0.061, 0.223]);
    const registered: [string, unknown][] = [];

    // WHEN: the sog lane renders
    render(
      <Lane
        id="sog"
        registerPlot={(id, plot) => {
          registered.push([id, plot]);
        }}
        bus={bus}
      />,
    );

    // THEN: the value is unit-spaced and the created plot was registered under its id
    expect(screen.getByText('SPEED OVER GROUND')).toBeInTheDocument();
    expect(screen.getByText('0.22 m/s')).toBeInTheDocument();
    expect(MockUPlot.instances).toHaveLength(1);
    expect(registered[0]).toEqual(['sog', MockUPlot.instances[0]]);
  });

  it('renders an em dash when the latest sample is a gap', () => {
    // GIVEN: a bus whose latest roll sample is null
    const bus = makeBus([null, 0.223]);

    // WHEN: the roll lane renders
    render(<Lane id="roll" registerPlot={() => {}} bus={bus} />);

    // THEN: the value cell shows an em dash
    expect(screen.getByText('—')).toBeInTheDocument();
  });

  it('unregisters and destroys its plot on unmount', () => {
    // GIVEN: a mounted lane with a recorded registration
    const bus = makeBus([-0.061, 0.223]);
    const registered: [string, unknown][] = [];
    const view = render(
      <Lane
        id="roll"
        registerPlot={(id, plot) => {
          registered.push([id, plot]);
        }}
        bus={bus}
      />,
    );

    // WHEN: the lane unmounts
    view.unmount();

    // THEN: the plot is unregistered then destroyed
    expect(registered).toEqual([
      ['roll', MockUPlot.instances[0]],
      ['roll', null],
    ]);
    expect(MockUPlot.instances[0]?.destroyed).toBe(true);
  });
});
