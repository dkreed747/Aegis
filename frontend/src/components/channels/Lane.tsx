import { useEffect, useRef } from 'react';
import uPlot from 'uplot';

import styles from '@/components/channels/Lane.module.css';
import { laneRange } from '@/components/channels/laneScale';
import { fmtChannelValue } from '@/lib/format';
import { withAlpha } from '@/lib/color';
import { useStore } from '@/store';
import { telemetryBus, useTelemetry } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';
import { channelColor, LAYER_TOKENS } from '@/theme/themes';
import type { ThemeName } from '@/theme/themes';

export const LANE_PLOT_HEIGHT = 48;
const MIDLINE_ALPHA = 0.08;

export type RegisterPlot = (id: string, plot: uPlot | null) => void;

export interface LaneProps {
  id: string;
  registerPlot: RegisterPlot;
  bus?: TelemetryBus;
}

function drawMidline(u: uPlot, strokeStyle: string): void {
  const ctx = u.ctx;
  const y = Math.round(u.bbox.top + u.bbox.height / 2) + 0.5;
  ctx.save();
  ctx.strokeStyle = strokeStyle;
  ctx.lineWidth = window.devicePixelRatio || 1;
  ctx.beginPath();
  ctx.moveTo(u.bbox.left, y);
  ctx.lineTo(u.bbox.left + u.bbox.width, y);
  ctx.stroke();
  ctx.restore();
}

function laneOptions(id: string, theme: ThemeName, width: number): uPlot.Options {
  // Canvas hooks cannot read CSS vars; the midline color is computed from LAYER_TOKENS.
  const midline = withAlpha(LAYER_TOKENS[theme].ink, MIDLINE_ALPHA);
  return {
    width,
    height: LANE_PLOT_HEIGHT,
    legend: { show: false },
    cursor: { sync: { key: 'aegis' }, points: { show: false } },
    axes: [{ show: false }, { show: false }],
    scales: {
      x: { time: false },
      y: { range: (_u, dataMin, dataMax) => laneRange(dataMin, dataMax) },
    },
    series: [{}, { stroke: channelColor(id), width: 1.5, spanGaps: false }],
    hooks: {
      draw: [
        (u) => {
          drawMidline(u, midline);
        },
      ],
    },
  };
}

export function Lane({ id, registerPlot, bus = telemetryBus }: LaneProps) {
  const config = useStore((state) => state.config);
  const theme = useStore((state) => state.theme);
  useTelemetry(bus);
  const plotHostRef = useRef<HTMLDivElement | null>(null);

  const channelConfig = config?.channels.find((channel) => channel.id === id);
  const label = (channelConfig?.label ?? id).toUpperCase();
  const unit = channelConfig?.unit ?? '';
  const latest = bus.latestChannel(id);

  useEffect(() => {
    const host = plotHostRef.current;
    if (host === null) {
      return undefined;
    }
    const plot = new uPlot(laneOptions(id, theme, Math.max(1, host.clientWidth)), [[], []], host);
    registerPlot(id, plot);
    let observer: ResizeObserver | null = null;
    if (typeof ResizeObserver !== 'undefined') {
      observer = new ResizeObserver(() => {
        plot.setSize({ width: Math.max(1, host.clientWidth), height: LANE_PLOT_HEIGHT });
      });
      observer.observe(host);
    }
    return () => {
      observer?.disconnect();
      registerPlot(id, null);
      plot.destroy();
    };
  }, [id, theme, registerPlot]);

  return (
    <div className={styles.lane}>
      <div className={styles.head}>
        <span>{label}</span>
        <span className={styles.value}>{fmtChannelValue(latest?.v, unit)}</span>
      </div>
      <div ref={plotHostRef} className={styles.plot} />
    </div>
  );
}
