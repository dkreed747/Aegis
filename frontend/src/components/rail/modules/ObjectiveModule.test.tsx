import { render, screen } from '@testing-library/react';

import { ObjectiveModule } from '@/components/rail/modules/ObjectiveModule';
import { objectiveSummary } from '@/components/rail/summaries';
import { objectiveProgress } from '@/lib/mission';
import { useStore } from '@/store';
import type { WireFeature, WireObjective } from '@/transport/wire';

function objective(overrides: Partial<WireObjective> = {}): WireObjective {
  return {
    missionId: 'm-1',
    objectiveId: 'deadbeef-cafe',
    taskId: 't-1',
    state: 'EXECUTING',
    feedback: 'Leg 3 of 5',
    specializationTopic: 'UMAA::MM::BaseType::RouteObjectiveType',
    ageMs: 10,
    ...overrides,
  };
}

describe('ObjectiveModule', () => {
  beforeEach(() => {
    useStore.getState().clearMission();
  });

  it('derives progress from startMs and endMs', () => {
    // GIVEN: an objective spanning 1000..2000 ms
    const o = objective({ startMs: 1000, endMs: 2000 });

    // WHEN: progress is derived at various clock positions
    // THEN: it clamps to [0, 1] and interpolates linearly
    expect(objectiveProgress(o, 1500)).toBe(0.5);
    expect(objectiveProgress(o, 500)).toBe(0);
    expect(objectiveProgress(o, 2500)).toBe(1);
  });

  it('hides the progress bar when start or end is absent', () => {
    // GIVEN: an executing objective with no start/end
    useStore.setState({ objective: objective() });

    // WHEN: rendered
    render(<ObjectiveModule nowMs={1500} />);

    // THEN: there is no progress track and the ETA shows an em dash
    expect(screen.queryByTestId('objective-progress-track')).toBeNull();
    expect(screen.getByText('ETA —')).toBeInTheDocument();

    // THEN: the summary falls back to the state word
    expect(objectiveSummary(useStore.getState())).toBe('EXECUTING');
  });

  it('fills the progress bar and shows title, status and feedback', () => {
    // GIVEN: an objective 50% through its window with a name
    useStore.setState({
      objective: objective({ name: 'R-104', startMs: 1000, endMs: 2000 }),
    });

    // WHEN: rendered at nowMs 1500
    render(<ObjectiveModule nowMs={1500} />);

    // THEN: the title combines the specialization kind and the name
    expect(screen.getByText('RouteObjective · R-104')).toBeInTheDocument();
    expect(screen.getByText('EXECUTING')).toBeInTheDocument();
    expect(screen.getByText('Leg 3 of 5')).toBeInTheDocument();

    // THEN: the fill width matches the derived progress
    expect(screen.getByTestId('objective-progress-fill').style.width).toBe('50%');
  });

  it('falls back to the objective id and generic kind without name or topic', () => {
    // GIVEN: an objective with no name and no specialization topic
    useStore.setState({
      objective: {
        missionId: 'm-1',
        objectiveId: 'deadbeef-cafe',
        taskId: 't-1',
        state: 'EXECUTING',
        feedback: '',
        ageMs: 10,
      },
    });

    // WHEN: rendered
    render(<ObjectiveModule nowMs={0} />);

    // THEN: the title uses the generic kind and the shortened id
    expect(screen.getByText('Objective · deadbeef')).toBeInTheDocument();
  });

  it('lists point shapes of a linked objective feature as waypoints', () => {
    // GIVEN: an objective linked to a feature carrying waypoint points
    const route: WireFeature = {
      id: 'route-1',
      kindId: 'objective',
      specializationTopic: 'UMAA::MM::BaseType::RouteObjectiveType',
      label: 'Survey Route',
      styleHint: 'route',
      decoded: true,
      shapes: [
        { type: 'point', position: [42.2201, -80.0651], label: 'WP1' },
        { type: 'point', position: [42.2211, -80.0641], label: 'WP2' },
        {
          type: 'polyline',
          points: [
            [42.2201, -80.0651],
            [42.2211, -80.0641],
          ],
        },
      ],
    };
    useStore.setState({ objective: objective({ featureId: 'route-1' }), features: [route] });

    // WHEN: rendered
    render(<ObjectiveModule nowMs={0} />);

    // THEN: each point shape becomes a waypoint row at 4 decimal places
    expect(screen.getByText('WP1')).toBeInTheDocument();
    expect(screen.getByText('42.2201, -80.0651')).toBeInTheDocument();
    expect(screen.getByText('WP2')).toBeInTheDocument();
    expect(screen.getByText('42.2211, -80.0641')).toBeInTheDocument();
  });

  it('shows the empty state without an objective', () => {
    // GIVEN: no objective
    // WHEN: rendered
    render(<ObjectiveModule />);

    // THEN: the placeholder appears and the summary is an em dash
    expect(screen.getByText('No active objective')).toBeInTheDocument();
    expect(objectiveSummary(useStore.getState())).toBe('—');
  });
});
