import type { StateCreator } from 'zustand';

import type { StoreState } from '@/store';
import type { ConnState } from '@/transport/ConnectionMachine';
import type { ConfigDoc, HealthDoc, ParsedHello, VehicleRow } from '@/transport/wire';

export interface SessionSlice {
  connState: ConnState;
  hello: ParsedHello | null;
  vehicles: VehicleRow[];
  selectedVehicleId: string | null;
  config: ConfigDoc | null;
  health: HealthDoc | null;
  clockSkewMs: number;
  sessionStartMs: number | null;
  replayAvailable: boolean;
  //! Wall clock when the link was declared down, and when data last arrived.
  //! Both null whenever the link is up; the pair is what the comms banner and
  //! the LiveChip count from.
  offlineSinceMs: number | null;
  lastContactMs: number | null;
  setReplayAvailable: (replayAvailable: boolean) => void;
  setConnState: (connState: ConnState) => void;
  setLinkDown: (offlineSinceMs: number, lastContactMs: number | null) => void;
  clearLinkDown: () => void;
  setHello: (hello: ParsedHello, clockSkewMs: number, sessionStartMs: number) => void;
  setVehicles: (vehicles: VehicleRow[]) => void;
  setSelectedVehicleId: (id: string | null) => void;
  setConfig: (config: ConfigDoc) => void;
  setHealth: (health: HealthDoc) => void;
  clearSession: () => void;
}

export const createSessionSlice: StateCreator<
  StoreState,
  [['zustand/persist', unknown]],
  [],
  SessionSlice
> = (set) => ({
  connState: 'idle',
  hello: null,
  vehicles: [],
  selectedVehicleId: null,
  config: null,
  health: null,
  clockSkewMs: 0,
  sessionStartMs: null,
  replayAvailable: false,
  offlineSinceMs: null,
  lastContactMs: null,
  setReplayAvailable: (replayAvailable) =>
    set((state) => (state.replayAvailable === replayAvailable ? state : { replayAvailable })),
  setConnState: (connState) =>
    set((state) => (state.connState === connState ? state : { connState })),
  setLinkDown: (offlineSinceMs, lastContactMs) => set({ offlineSinceMs, lastContactMs }),
  clearLinkDown: () =>
    set((state) => (state.offlineSinceMs === null ? state : { offlineSinceMs: null })),
  setHello: (hello, clockSkewMs, sessionStartMs) => set({ hello, clockSkewMs, sessionStartMs }),
  setVehicles: (vehicles) => set({ vehicles }),
  setSelectedVehicleId: (selectedVehicleId) => set({ selectedVehicleId }),
  setConfig: (config) => set({ config }),
  setHealth: (health) => set({ health }),
  clearSession: () =>
    set({
      hello: null,
      health: null,
      sessionStartMs: null,
      replayAvailable: false,
      offlineSinceMs: null,
      lastContactMs: null,
    }),
});
