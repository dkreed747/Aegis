import { create } from 'zustand';
import { persist } from 'zustand/middleware';

import { createMissionSlice } from '@/store/missionSlice';
import type { MissionSlice } from '@/store/missionSlice';
import { createSessionSlice } from '@/store/sessionSlice';
import type { SessionSlice } from '@/store/sessionSlice';
import { createUiSlice } from '@/store/uiSlice';
import type { UiSlice } from '@/store/uiSlice';

export type StoreState = UiSlice & SessionSlice & MissionSlice;

export const useStore = create<StoreState>()(
  persist(
    (...args) => ({
      ...createUiSlice(...args),
      ...createSessionSlice(...args),
      ...createMissionSlice(...args),
    }),
    {
      name: 'aegis-ui',
      version: 1,
      partialize: (state) => ({
        theme: state.theme,
        mode: state.mode,
        railOpen: state.railOpen,
        drawerOpen: state.drawerOpen,
        chan: state.chan,
        modOpen: state.modOpen,
      }),
    },
  ),
);
