import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

import { ZonesModule } from '@/components/rail/modules/ZonesModule';
import { zonesSummary } from '@/components/rail/summaries';
import { useStore } from '@/store';
import type { WireFeature } from '@/transport/wire';

const ZONES: WireFeature[] = [
  {
    id: 'zone-alpha',
    kindId: 'conditional',
    specializationTopic: 'UMAA::MM::Conditional::WaterZoneConditionalType',
    label: 'OpArea Alpha',
    styleHint: 'keepIn',
    decoded: true,
    shapes: [],
    ceiling: { value: 0, ref: 'DEPTH' },
    floor: { value: 2, ref: 'ASF' },
  },
  {
    id: 'zone-bravo',
    kindId: 'conditional',
    specializationTopic: 'UMAA::MM::Conditional::WaterZoneConditionalType',
    label: 'No-Go Bravo',
    styleHint: 'keepOut',
    decoded: true,
    shapes: [],
    ceiling: { value: 3, ref: 'DEPTH' },
    floor: { value: 15, ref: 'DEPTH' },
  },
  {
    id: 'zone-unknown',
    kindId: 'conditional',
    specializationTopic: 'UMAA::MM::Conditional::MysteryConditionalType',
    label: 'Mystery Zone',
    styleHint: 'neutral',
    decoded: false,
    shapes: [],
  },
];

describe('ZonesModule', () => {
  beforeEach(() => {
    useStore.getState().clearMission();
    useStore.setState({ selectedZone: null });
  });

  it('renders a row per conditional feature with type words and elevations', () => {
    // GIVEN: two decoded zones and one undecoded zone
    useStore.setState({ features: ZONES });

    // WHEN: the module renders
    render(<ZonesModule />);

    // THEN: names, type words and formatted ceiling/floor pairs appear
    expect(screen.getByText('OpArea Alpha')).toBeInTheDocument();
    expect(screen.getByText('KEEP-IN')).toBeInTheDocument();
    expect(screen.getByText('Ceiling 0 m depth')).toBeInTheDocument();
    expect(screen.getByText('Floor 2 m above floor')).toBeInTheDocument();
    expect(screen.getByText('No-Go Bravo')).toBeInTheDocument();
    expect(screen.getByText('KEEP-OUT')).toBeInTheDocument();
    expect(screen.getByText('Ceiling 3 m depth')).toBeInTheDocument();
    expect(screen.getByText('Floor 15 m depth')).toBeInTheDocument();

    // THEN: the undecoded zone is listed as NOT DECODED with em-dash elevations
    expect(screen.getByText('Mystery Zone')).toBeInTheDocument();
    expect(screen.getByText('NOT DECODED')).toBeInTheDocument();
    expect(screen.getByText('Ceiling —')).toBeInTheDocument();
  });

  it('selects on click, deselects on second click, switches on another row', async () => {
    // GIVEN: the zones rendered
    useStore.setState({ features: ZONES });
    render(<ZonesModule />);
    const alphaRow = screen.getByText('OpArea Alpha');
    const bravoRow = screen.getByText('No-Go Bravo');

    // WHEN: alpha is clicked
    await userEvent.click(alphaRow);
    // THEN: alpha is the selected zone
    expect(useStore.getState().selectedZone).toBe('zone-alpha');

    // WHEN: alpha is clicked again
    await userEvent.click(alphaRow);
    // THEN: the selection clears
    expect(useStore.getState().selectedZone).toBeNull();

    // WHEN: alpha then bravo are clicked
    await userEvent.click(alphaRow);
    await userEvent.click(bravoRow);
    // THEN: the selection moves to bravo
    expect(useStore.getState().selectedZone).toBe('zone-bravo');
  });

  it('shows an empty state without conditional features', () => {
    // GIVEN: no features
    // WHEN: the module renders
    render(<ZonesModule />);

    // THEN: the empty message appears
    expect(screen.getByText('No zones reported')).toBeInTheDocument();
  });

  it('computes the collapsed summary from styleHints', () => {
    // GIVEN: the zones in the store
    useStore.setState({ features: ZONES });

    // WHEN: the summary is computed
    // THEN: it counts keep-in and keep-out zones
    expect(zonesSummary(useStore.getState())).toBe('1 keep-in · 1 keep-out');
  });
});
