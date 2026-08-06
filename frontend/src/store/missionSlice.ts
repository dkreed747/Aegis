import type { StateCreator } from 'zustand';

import type { StoreState } from '@/store';
import type {
  MissionStateContent,
  StateEventDoc,
  WireFeature,
  WireObjective,
  WirePayload,
} from '@/transport/wire';

export interface MissionSlice {
  stateSeq: number | null;
  objective: WireObjective | null;
  objectives: WireObjective[];
  features: WireFeature[];
  payloads: WirePayload[];
  applySnapshotState: (content: MissionStateContent, stateSeq: number | null) => void;
  applyStateEvent: (doc: StateEventDoc) => void;
  clearMission: () => void;
}

interface MissionData {
  stateSeq: number | null;
  objective: WireObjective | null;
  objectives: WireObjective[];
  features: WireFeature[];
  payloads: WirePayload[];
}

function emptyMission(): MissionData {
  return { stateSeq: null, objective: null, objectives: [], features: [], payloads: [] };
}

export const createMissionSlice: StateCreator<
  StoreState,
  [['zustand/persist', unknown]],
  [],
  MissionSlice
> = (set) => ({
  ...emptyMission(),
  applySnapshotState: (content, stateSeq) =>
    set({
      stateSeq,
      objective: content.objective,
      objectives: content.objectives,
      features: content.features,
      payloads: content.payloads,
    }),
  applyStateEvent: (doc) =>
    set((state) => {
      if (state.stateSeq !== null && doc.stateSeq < state.stateSeq) {
        return state;
      }
      return {
        stateSeq: doc.stateSeq,
        objective: doc.objective ?? null,
        objectives: doc.objectives ?? [],
        features: doc.features ?? [],
        payloads: doc.payloads ?? [],
      };
    }),
  clearMission: () => set(emptyMission()),
});
