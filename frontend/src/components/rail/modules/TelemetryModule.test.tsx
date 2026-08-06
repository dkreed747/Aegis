import { render, screen } from '@testing-library/react';

import { TelemetryModule } from '@/components/rail/modules/TelemetryModule';
import { TelemetryBus } from '@/telemetry/TelemetryBus';
import { parseHello } from '@/transport/wire';
import type { HelloRaw } from '@/transport/wire';

const HELLO: HelloRaw = {
  v: 1,
  sessionId: 's_1',
  serverMs: 1700000000123,
  snapshotSeq: 1,
  tickHz: 20,
  heartbeatMs: 10000,
  mode: 'live',
  poseOrder: ['lat', 'lon', 'hdgTrue', 'course', 'depth', 'alt', 'roll', 'pitch', 'yaw', 'ageMs'],
  channelOrder: [
    'roll',
    'pitch',
    'yaw',
    'rollRate',
    'pitchRate',
    'yawRate',
    'sog',
    'stw',
    'depth',
    'altitude',
    'surge',
    'sway',
    'heave',
  ],
};

describe('TelemetryModule', () => {
  it('renders an em dash for every field when the bus is empty', () => {
    // GIVEN: a bus with no telemetry
    const bus = new TelemetryBus();

    // WHEN: the module renders
    render(<TelemetryModule bus={bus} />);

    // THEN: all nine value cells show an em dash under their labels
    expect(screen.getAllByText('—')).toHaveLength(9);
    for (const label of [
      'Latitude',
      'Longitude',
      'Heading',
      'Speed (SOG)',
      'Depth',
      'Alt above floor',
      'Roll',
      'Pitch',
      'Nav age',
    ]) {
      expect(screen.getByText(label)).toBeInTheDocument();
    }
  });

  it('renders formatted values from a seeded bus', () => {
    // GIVEN: a bus bound by name and seeded with a pose tick plus an sog channel value
    const bus = new TelemetryBus();
    const hello = parseHello(HELLO);
    bus.bind(hello.poseIndex, hello.channelOrder);
    const c: (number | null)[] = new Array<number | null>(13).fill(null);
    c[6] = 0.223;
    bus.pushTick({
      v: 1,
      t: 1000,
      seq: 1,
      p: [42.218514, -80.065171, 356.62, 354.2, 7.61, 10.44, -0.061, -5.558, 356.62, 100],
      c,
    });

    // WHEN: the module renders
    render(<TelemetryModule bus={bus} />);

    // THEN: each cell shows its formatted value per the format spec
    expect(screen.getByText('42.218514')).toBeInTheDocument();
    expect(screen.getByText('-80.065171')).toBeInTheDocument();
    expect(screen.getByText('356.6')).toBeInTheDocument();
    expect(screen.getByText('0.22')).toBeInTheDocument();
    expect(screen.getByText('7.6')).toBeInTheDocument();
    expect(screen.getByText('10.4')).toBeInTheDocument();
    expect(screen.getByText('-0.06')).toBeInTheDocument();
    expect(screen.getByText('-5.56')).toBeInTheDocument();
    expect(screen.getByText('0.10')).toBeInTheDocument();
    expect(screen.queryByText('—')).not.toBeInTheDocument();
  });
});
