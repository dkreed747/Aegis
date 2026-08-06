import type { StateCreator } from 'zustand';

import type { ThemeName } from '@/theme/themes';

export interface UiSlice {
  theme: ThemeName;
  setTheme: (theme: ThemeName) => void;
  toggleTheme: () => void;
}

export const createUiSlice: StateCreator<UiSlice, [['zustand/persist', unknown]], [], UiSlice> = (
  set,
) => ({
  theme: 'dark',
  setTheme: (theme) => set({ theme }),
  toggleTheme: () => set((state) => ({ theme: state.theme === 'dark' ? 'light' : 'dark' })),
});
