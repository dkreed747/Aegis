import type { ComponentType } from 'react';

import { TelemetryModule } from '@/components/rail/modules/TelemetryModule';
import { fmtHeading, fmtMeters1, fmtSpeed } from '@/lib/format';
import { telemetryBus } from '@/telemetry/TelemetryBus';

export interface ModuleDef {
  key: string;
  title: string;
  Component: ComponentType;
  computeSummary: () => string;
  defaultOpen: boolean;
}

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
];
