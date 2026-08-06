import 'uplot/dist/uPlot.min.css';

import { useCallback, useEffect, useRef } from 'react';
import type uPlot from 'uplot';

import { ChannelChips } from '@/components/channels/ChannelChips';
import styles from '@/components/channels/ChannelsDrawer.module.css';
import { Lane } from '@/components/channels/Lane';
import { RING_CAPACITY } from '@/telemetry/ChannelRing';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';
import { useStore } from '@/store';

interface LaneFeed {
  plot: uPlot;
  t: number[];
  v: (number | null)[];
  data: uPlot.AlignedData;
}

const tScratch = new Float64Array(RING_CAPACITY);
const vScratch = new Float64Array(RING_CAPACITY);

function feedLane(bus: TelemetryBus, id: string, feed: LaneFeed): void {
  const ring = bus.ring(id);
  const count = ring === undefined ? 0 : ring.snapshotInto(tScratch, vScratch);
  feed.t.length = count;
  feed.v.length = count;
  for (let i = 0; i < count; i += 1) {
    feed.t[i] = tScratch[i] as number;
    const raw = vScratch[i] as number;
    feed.v[i] = Number.isNaN(raw) ? null : raw;
  }
  feed.plot.setData(feed.data, false);
  if (count === 0) {
    feed.plot.redraw();
    return;
  }
  const tMin = feed.t[0] as number;
  const tMax = feed.t[count - 1] as number;
  const flat = tMin === tMax;
  feed.plot.setScale('x', {
    min: flat ? tMin - 0.5 : tMin,
    max: flat ? tMax + 0.5 : tMax,
  });
}

export interface ChannelsDrawerProps {
  bus?: TelemetryBus;
}

export function ChannelsDrawer({ bus = telemetryBus }: ChannelsDrawerProps) {
  const hello = useStore((state) => state.hello);
  const chan = useStore((state) => state.chan);
  const lanesRef = useRef(new Map<string, LaneFeed>());

  const registerPlot = useCallback(
    (id: string, plot: uPlot | null) => {
      if (plot === null) {
        lanesRef.current.delete(id);
        return;
      }
      const t: number[] = [];
      const v: (number | null)[] = [];
      const feed: LaneFeed = { plot, t, v, data: [t, v] as uPlot.AlignedData };
      lanesRef.current.set(id, feed);
      if (!document.hidden) {
        feedLane(bus, id, feed);
      }
    },
    [bus],
  );

  useEffect(() => {
    // bus.subscribe already delivers on the shared <=10 Hz raf gate; the drawer being
    // unmounted while closed is what guarantees zero plot work then.
    return bus.subscribe(() => {
      if (document.hidden) {
        return;
      }
      for (const [id, feed] of lanesRef.current) {
        feedLane(bus, id, feed);
      }
    });
  }, [bus]);

  const activeIds = (hello?.channelOrder ?? []).filter((id) => chan[id] ?? false);

  return (
    <div>
      <ChannelChips />
      <div className={styles.grid}>
        {activeIds.map((id) => (
          <Lane key={id} id={id} registerPlot={registerPlot} bus={bus} />
        ))}
      </div>
    </div>
  );
}
