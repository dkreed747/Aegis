import { useStore } from '@/store';
import type { MissionStateContent, StateEventDoc, WireFeature } from '@/transport/wire';

function feature(id: string, label: string): WireFeature {
  return {
    id,
    kindId: 'conditional',
    specializationTopic: 'UMAA::MM::Conditional::WaterZoneConditionalType',
    label,
    styleHint: 'keepIn',
    decoded: true,
    shapes: [],
  };
}

function content(features: WireFeature[]): MissionStateContent {
  return { objective: null, objectives: [], features, payloads: [] };
}

function stateEvent(stateSeq: number, features: WireFeature[]): StateEventDoc {
  return { v: 1, stateSeq, objective: null, objectives: [], features, payloads: [] };
}

describe('missionSlice', () => {
  beforeEach(() => {
    useStore.getState().clearMission();
  });

  it('applies snapshot state and records its stateSeq', () => {
    // GIVEN: a snapshot carrying one feature at stateSeq 5
    // WHEN: the snapshot state is applied
    useStore.getState().applySnapshotState(content([feature('a', 'Alpha')]), 5);

    // THEN: the slice holds the feature and the sequence
    expect(useStore.getState().stateSeq).toBe(5);
    expect(useStore.getState().features.map((f) => f.label)).toEqual(['Alpha']);
  });

  it('ignores a state event older than the applied snapshot stateSeq', () => {
    // GIVEN: snapshot state applied at stateSeq 5
    useStore.getState().applySnapshotState(content([feature('a', 'Alpha')]), 5);

    // WHEN: a racing state event with stateSeq 4 arrives
    useStore.getState().applyStateEvent(stateEvent(4, [feature('b', 'Stale')]));

    // THEN: the older event is discarded
    expect(useStore.getState().stateSeq).toBe(5);
    expect(useStore.getState().features.map((f) => f.label)).toEqual(['Alpha']);
  });

  it('applies a state event at or beyond the snapshot stateSeq', () => {
    // GIVEN: snapshot state applied at stateSeq 5
    useStore.getState().applySnapshotState(content([feature('a', 'Alpha')]), 5);

    // WHEN: a newer state event with stateSeq 6 arrives
    useStore.getState().applyStateEvent(stateEvent(6, [feature('c', 'Bravo')]));

    // THEN: the event replaces the mission state
    expect(useStore.getState().stateSeq).toBe(6);
    expect(useStore.getState().features.map((f) => f.label)).toEqual(['Bravo']);
  });

  it('accepts state events when no snapshot has been applied yet', () => {
    // GIVEN: a cleared mission slice
    // WHEN: the first state event arrives
    useStore.getState().applyStateEvent(stateEvent(3, [feature('a', 'Alpha')]));

    // THEN: it is applied
    expect(useStore.getState().stateSeq).toBe(3);
    expect(useStore.getState().features).toHaveLength(1);
  });

  it('clears everything on clearMission', () => {
    // GIVEN: populated mission state
    useStore.getState().applySnapshotState(content([feature('a', 'Alpha')]), 5);

    // WHEN: the mission is cleared (vehicle switch)
    useStore.getState().clearMission();

    // THEN: the slice returns to empty
    expect(useStore.getState().stateSeq).toBeNull();
    expect(useStore.getState().features).toEqual([]);
    expect(useStore.getState().payloads).toEqual([]);
    expect(useStore.getState().objective).toBeNull();
  });
});
