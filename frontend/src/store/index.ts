import { create } from 'zustand';
import { persist } from 'zustand/middleware';

import { createMissionSlice } from '@/store/missionSlice';
import type { MissionSlice } from '@/store/missionSlice';
import {
  createOverlaysSlice,
  mergePersistedOverlays,
  persistableOverlays,
} from '@/store/overlaysSlice';
import type { OverlaysSlice } from '@/store/overlaysSlice';
import { createSessionSlice } from '@/store/sessionSlice';
import type { SessionSlice } from '@/store/sessionSlice';
import { createUiSlice } from '@/store/uiSlice';
import type { UiSlice } from '@/store/uiSlice';

export type StoreState = UiSlice & SessionSlice & MissionSlice & OverlaysSlice;

export const useStore = create<StoreState>()(
  persist(
    (...args) => ({
      ...createUiSlice(...args),
      ...createSessionSlice(...args),
      ...createMissionSlice(...args),
      ...createOverlaysSlice(...args),
    }),
    {
      name: 'aegis-ui',
      version: 1,
      partialize: (state) => ({
        theme: state.theme,
        mode: state.mode,
        playPct: state.playPct,
        railOpen: state.railOpen,
        drawerOpen: state.drawerOpen,
        chan: state.chan,
        modOpen: state.modOpen,
        overlays: persistableOverlays(state.overlays),
      }),
      merge: (persisted, current) => {
        const saved = (persisted ?? {}) as Record<string, unknown>;
        return {
          ...current,
          ...saved,
          overlays: mergePersistedOverlays(saved.overlays),
        };
      },
    },
  ),
);
