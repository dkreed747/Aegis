import { render, screen } from '@testing-library/react';

import { DataSourcesBadge } from '@/components/header/DataSourcesBadge';
import { useStore } from '@/store';
import type { ConfigDoc, ConfigTopicRow, HealthDoc } from '@/transport/wire';

function configTopic(id: string): ConfigTopicRow {
  return {
    id,
    topic: `UMAA::${id}Type`,
    type: `${id}Type`,
    staleAfterS: 0.5,
    lateJoin: false,
    configured: true,
    supported: true,
  };
}

const CONFIG: ConfigDoc = {
  v: 1,
  capabilities: { live: true, replay: false, tickHz: 20, heartbeatMs: 10000, maxSessions: 32 },
  channels: [],
  topics: [configTopic('GlobalPose'), configTopic('Speed')],
};

// One configured topic live, one configured topic dead, three unrelated topics
// discovered on the bus. The wire's own fresh/total would read 4/5.
const HEALTH: HealthDoc = {
  fresh: 4,
  total: 5,
  topics: [
    { id: 'GlobalPose', liveness: 'LIVE', stale: false, ageMs: 40 },
    { id: 'Speed', liveness: 'DEAD', stale: true, samples: 12, ageMs: 60000 },
    { id: 'Other1', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
    { id: 'Other2', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
    { id: 'Other3', configured: false, liveness: 'LIVE', stale: false, ageMs: 5 },
  ],
};

describe('DataSourcesBadge', () => {
  afterEach(() => {
    useStore.setState({ config: null, health: null, connState: 'idle', popover: null });
  });

  it('counts only configured topics, not everything discovered on the bus', () => {
    // GIVEN: 1 of 2 configured topics live, plus 3 live unconfigured ones
    useStore.setState({ config: CONFIG, health: HEALTH, connState: 'live' });

    // WHEN: the badge renders
    render(<DataSourcesBadge />);

    // THEN: it reads 1 / 2, not the wire's flattering 4 / 5
    expect(screen.getByText('1 / 2 sources')).toBeInTheDocument();
  });

  it('stops reporting counts at all once the link is down', () => {
    // GIVEN: health that was fully live at the moment the link dropped
    useStore.setState({
      config: CONFIG,
      health: { fresh: 2, total: 2, topics: [HEALTH.topics[0]!, HEALTH.topics[0]!] },
      connState: 'offline',
    });

    // WHEN: the badge renders
    render(<DataSourcesBadge />);

    // THEN: it shows em dashes rather than freezing on the last good numbers
    expect(screen.getByText('— / — sources')).toBeInTheDocument();
  });

  it('shows em dashes before any health has arrived', () => {
    // GIVEN: a session with config but no health yet
    useStore.setState({ config: CONFIG, health: null, connState: 'connecting' });

    // WHEN: the badge renders
    render(<DataSourcesBadge />);

    // THEN: it does not claim 0 / 2
    expect(screen.getByText('— / — sources')).toBeInTheDocument();
  });
});
