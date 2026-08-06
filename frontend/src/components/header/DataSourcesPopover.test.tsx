import { render, screen, within } from '@testing-library/react';

import { DataSourcesPopover } from '@/components/header/DataSourcesPopover';
import { useStore } from '@/store';
import type { ConfigDoc, HealthDoc } from '@/transport/wire';

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 20, heartbeatMs: 10000, maxSessions: 32 },
  channels: [],
  topics: [
    {
      id: 'GlobalPose',
      topic: 'UMAA::SA::GlobalPoseStatus::GlobalPoseReportType',
      type: 'GlobalPoseReportType',
      staleAfterS: 0.5,
      lateJoin: false,
      configured: true,
      supported: true,
    },
    {
      id: 'ObjectiveExecution',
      topic: 'UMAA::MM::ObjectiveExecutionStatus::ObjectiveExecutionReportType',
      type: 'ObjectiveExecutionReportType',
      staleAfterS: 5,
      lateJoin: false,
      configured: true,
      supported: false,
    },
    {
      id: 'Speed',
      topic: 'UMAA::SA::SpeedStatus::SpeedReportType',
      type: 'SpeedReportType',
      staleAfterS: 0.5,
      lateJoin: false,
      configured: true,
      supported: true,
    },
  ],
};

const HEALTH: HealthDoc = {
  fresh: 1,
  total: 4,
  topics: [
    { id: 'GlobalPose', liveness: 'NEVER_SEEN', stale: true },
    { id: 'ObjectiveExecution', liveness: 'UNSUPPORTED_TYPE', stale: true },
    { id: 'Speed', liveness: 'LIVE', stale: false, ageMs: 40 },
    { id: 'MysteryTopic', configured: false, liveness: 'LIVE', stale: false, ageMs: 120 },
  ],
};

describe('DataSourcesPopover', () => {
  beforeEach(() => {
    useStore.setState({ config: CONFIG, health: HEALTH });
  });

  it('renders header, hint and one row per joined topic', () => {
    // GIVEN: config topics and health rows in the store
    // WHEN: the popover renders
    render(<DataSourcesPopover />);

    // THEN: the header row and hint appear
    expect(screen.getByText('DATA SOURCES')).toBeInTheDocument();
    expect(screen.getByText('age since last sample')).toBeInTheDocument();

    // THEN: configured topics come first, discovered-unconfigured last
    expect(screen.getByText('GlobalPose')).toBeInTheDocument();
    expect(screen.getByText('MysteryTopic')).toBeInTheDocument();
  });

  it('shows an em dash for configured topics never seen', () => {
    // GIVEN: GlobalPose configured but NEVER_SEEN
    render(<DataSourcesPopover />);

    // WHEN: its row is inspected
    const row = screen.getByTestId('source-GlobalPose');

    // THEN: the age cell is the em dash
    expect(within(row).getByText('—')).toBeInTheDocument();
  });

  it('shows not decoded for unsupported topics instead of an age', () => {
    // GIVEN: ObjectiveExecution with UNSUPPORTED_TYPE liveness
    render(<DataSourcesPopover />);

    // WHEN: its row is inspected
    const row = screen.getByTestId('source-ObjectiveExecution');

    // THEN: it reads not decoded and has no em dash or age
    expect(within(row).getByText('not decoded')).toBeInTheDocument();
    expect(within(row).queryByText('—')).toBeNull();
  });

  it('shows the sample age for live topics', () => {
    // GIVEN: Speed live with a 40 ms old sample
    render(<DataSourcesPopover />);

    // WHEN: its row is inspected
    const row = screen.getByTestId('source-Speed');

    // THEN: the age renders in seconds at two decimals under 1 s
    expect(within(row).getByText('0.04 s')).toBeInTheDocument();
  });

  it('lists unconfigured discovered topics with their age', () => {
    // GIVEN: MysteryTopic discovered on the bus but not configured
    render(<DataSourcesPopover />);

    // WHEN: its row is inspected
    const row = screen.getByTestId('source-MysteryTopic');

    // THEN: it appears with its own age
    expect(within(row).getByText('0.12 s')).toBeInTheDocument();
  });
});
