import type { StateCreator } from 'zustand';

import type { StoreState } from '@/store';
import type { ThemeName } from '@/theme/themes';

export type ConsoleMode = 'live' | 'replay';
export type PopoverId = 'veh' | 'health' | 'layers';

export interface ToastState {
  id: number;
  text: string;
}

export interface UiSlice {
  theme: ThemeName;
  setTheme: (theme: ThemeName) => void;
  toggleTheme: () => void;
  mode: ConsoleMode;
  setMode: (mode: ConsoleMode) => void;
  playing: boolean;
  togglePlaying: () => void;
  playPct: number;
  setPlayPct: (pct: number) => void;
  popover: PopoverId | null;
  setPopover: (popover: PopoverId | null) => void;
  toast: ToastState | null;
  showToast: (text: string) => void;
  clearToast: () => void;
  railOpen: boolean;
  toggleRail: () => void;
  drawerOpen: boolean;
  toggleDrawer: () => void;
  chan: Record<string, boolean>;
  toggleChan: (id: string) => void;
  modOpen: Record<string, boolean>;
  toggleModule: (key: string, defaultOpen: boolean) => void;
  selectedZone: string | null;
  setSelectedZone: (id: string | null) => void;
  worldExpanded: boolean;
  setWorldExpanded: (expanded: boolean) => void;
}

let nextToastId = 1;

export const createUiSlice: StateCreator<
  StoreState,
  [['zustand/persist', unknown]],
  [],
  UiSlice
> = (set) => ({
  theme: 'dark',
  setTheme: (theme) => set({ theme }),
  toggleTheme: () => set((state) => ({ theme: state.theme === 'dark' ? 'light' : 'dark' })),
  mode: 'live',
  setMode: (mode) => set((state) => (state.mode === mode ? state : { mode, playing: false })),
  playing: false,
  togglePlaying: () => set((state) => ({ playing: !state.playing })),
  playPct: 0,
  setPlayPct: (pct) => set({ playPct: Math.min(100, Math.max(0, pct)) }),
  popover: null,
  setPopover: (popover) => set((state) => (state.popover === popover ? state : { popover })),
  toast: null,
  showToast: (text) => {
    nextToastId += 1;
    set({ toast: { id: nextToastId, text } });
  },
  clearToast: () => set({ toast: null }),
  railOpen: true,
  toggleRail: () => set((state) => ({ railOpen: !state.railOpen })),
  drawerOpen: false,
  toggleDrawer: () => set((state) => ({ drawerOpen: !state.drawerOpen })),
  chan: { roll: true, pitch: true, depth: true },
  toggleChan: (id) =>
    set((state) => ({ chan: { ...state.chan, [id]: !(state.chan[id] ?? false) } })),
  modOpen: {},
  toggleModule: (key, defaultOpen) =>
    set((state) => ({
      modOpen: { ...state.modOpen, [key]: !(state.modOpen[key] ?? defaultOpen) },
    })),
  selectedZone: null,
  setSelectedZone: (selectedZone) =>
    set((state) => (state.selectedZone === selectedZone ? state : { selectedZone })),
  worldExpanded: false,
  setWorldExpanded: (worldExpanded) =>
    set((state) => (state.worldExpanded === worldExpanded ? state : { worldExpanded })),
});
