export type ThemeName = 'dark' | 'light';

export interface WorldTheme {
  bg: number;
  grid: number;
  water: number;
  floor: number;
  ink: string;
  fogFar: number;
}

export const WORLD_THEMES: Record<ThemeName, WorldTheme> = {
  dark: {
    bg: 0x0a0b0d,
    grid: 0x2a4a66,
    water: 0x58a6ff,
    floor: 0x23261f,
    ink: '#9aa0a8',
    fogFar: 260,
  },
  light: {
    bg: 0xe9ebee,
    grid: 0x8fb3d1,
    water: 0x2f6fbd,
    floor: 0xb8ad91,
    ink: '#5f6470',
    fogFar: 320,
  },
};

export interface LayerTokens {
  mapBg: string;
  green: string;
  red: string;
  blue: string;
  amber: string;
  ink: string;
}

export const LAYER_TOKENS: Record<ThemeName, LayerTokens> = {
  dark: {
    mapBg: '#0a0b0d',
    green: '#31c46c',
    red: '#e5534b',
    blue: '#58a6ff',
    amber: '#d9a13f',
    ink: '#e8e9ec',
  },
  light: {
    mapBg: '#e9ebee',
    green: '#1a9e50',
    red: '#cc3b33',
    blue: '#2f6fbd',
    amber: '#a87616',
    ink: '#1c1e22',
  },
};

export type ChannelId =
  | 'roll'
  | 'pitch'
  | 'yaw'
  | 'rollRate'
  | 'pitchRate'
  | 'yawRate'
  | 'sog'
  | 'stw'
  | 'depth'
  | 'altitude'
  | 'surge'
  | 'sway'
  | 'heave';

export const CHANNEL_COLORS: Record<ChannelId, string> = {
  roll: '#31c46c',
  pitch: '#58a6ff',
  yaw: '#d9a13f',
  rollRate: '#7fe0a8',
  pitchRate: '#8cc2ff',
  yawRate: '#ecc57e',
  sog: '#b28fe0',
  stw: '#d0b3f0',
  depth: '#e5788c',
  altitude: '#9aa0a8',
  surge: '#5fc9d8',
  sway: '#3aa8b8',
  heave: '#86dae6',
};

export const FALLBACK_CHANNEL_COLOR = '#9aa0a8';

export function channelColor(id: string): string {
  return (CHANNEL_COLORS as Record<string, string>)[id] ?? FALLBACK_CHANNEL_COLOR;
}
