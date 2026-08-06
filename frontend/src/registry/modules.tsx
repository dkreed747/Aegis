import type { ComponentType } from 'react';

import { ObjectiveModule } from '@/components/rail/modules/ObjectiveModule';
import { PayloadsModule } from '@/components/rail/modules/PayloadsModule';
import { TelemetryModule } from '@/components/rail/modules/TelemetryModule';
import { ZonesModule } from '@/components/rail/modules/ZonesModule';
import { WorldModule } from '@/components/world/WorldModule';
import { objectiveSummary, payloadsSummary, zonesSummary } from '@/components/rail/summaries';
import { fmtHeading, fmtMeters1, fmtSpeed } from '@/lib/format';
import { useStore } from '@/store';
import { telemetryBus } from '@/telemetry/TelemetryBus';

export interface ModuleDef {
  key: string;
  title: string;
  Component: ComponentType;
  computeSummary: () => string;
  defaultOpen: boolean;
}

// Design order.
export const MODULES: ModuleDef[] = [
  {
    key: 'telemetry',
    title: 'TELEMETRY',
    Component: TelemetryModule,
    defaultOpen: true,
    computeSummary: () => {
      const pose = telemetryBus.latestPose;
      const sog = telemetryBus.latestChannel('sog')?.v ?? null;
      return `${fmtMeters1(pose.depth)} m · ${fmtSpeed(sog)} m/s · ${fmtHeading(pose.hdgTrue)}°`;
    },
  },
  {
    key: 'world',
    title: 'WORLD VIEW · 3D',
    Component: WorldModule,
    defaultOpen: true,
    computeSummary: () => '',
  },
  {
    key: 'objective',
    title: 'OBJECTIVE',
    Component: ObjectiveModule,
    defaultOpen: true,
    computeSummary: () => objectiveSummary(useStore.getState()),
  },
  {
    key: 'zones',
    title: 'WATER ZONES',
    Component: ZonesModule,
    defaultOpen: false,
    computeSummary: () => zonesSummary(useStore.getState()),
  },
  {
    key: 'payloads',
    title: 'PAYLOADS',
    Component: PayloadsModule,
    defaultOpen: false,
    computeSummary: () => payloadsSummary(useStore.getState()),
  },
];
