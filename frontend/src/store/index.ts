import { create } from 'zustand';
import { persist } from 'zustand/middleware';

import { createUiSlice } from '@/store/uiSlice';
import type { UiSlice } from '@/store/uiSlice';

export type StoreState = UiSlice;

export const useStore = create<StoreState>()(
  persist((...args) => ({ ...createUiSlice(...args) }), {
    name: 'aegis-ui',
    version: 1,
    partialize: (state) => ({ theme: state.theme }),
  }),
);
