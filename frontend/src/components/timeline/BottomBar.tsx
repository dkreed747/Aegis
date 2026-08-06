import { useEffect, useState } from 'react';

import { ChannelsDrawer } from '@/components/channels/ChannelsDrawer';
import { CaretDown, CaretUp, ChartLine } from '@/components/common/Icon';
import styles from '@/components/timeline/BottomBar.module.css';
import { LiveChip } from '@/components/timeline/LiveChip';
import { TimelineBar } from '@/components/timeline/TimelineBar';
import { TransportButtons } from '@/components/timeline/TransportButtons';
import { fmtClockZ } from '@/lib/format';
import { useStore } from '@/store';

const EM_DASH = '—';

function SkewedClock() {
  const clockSkewMs = useStore((state) => state.clockSkewMs);
  const [nowMs, setNowMs] = useState(() => Date.now());

  useEffect(() => {
    const id = window.setInterval(() => {
      setNowMs(Date.now());
    }, 1000);
    return () => {
      window.clearInterval(id);
    };
  }, []);

  return <span className={styles.timeLabel}>{fmtClockZ(nowMs + clockSkewMs)}</span>;
}

export function BottomBar() {
  const mode = useStore((state) => state.mode);
  const connState = useStore((state) => state.connState);
  const sessionStartMs = useStore((state) => state.sessionStartMs);
  const drawerOpen = useStore((state) => state.drawerOpen);
  const toggleDrawer = useStore((state) => state.toggleDrawer);

  // TODO(aegis-#4): in REPLAY the labels track the recording extent once a real ReplayDataSource lands.
  const isReplay = mode === 'replay';

  return (
    <div className={styles.bar} data-testid="bottom-bar">
      <div className={styles.row}>
        {isReplay ? <TransportButtons /> : <LiveChip connState={connState} />}
        <span className={styles.timeLabel}>
          {isReplay || sessionStartMs === null ? EM_DASH : fmtClockZ(sessionStartMs)}
        </span>
        <TimelineBar />
        {isReplay ? <span className={styles.timeLabel}>{EM_DASH}</span> : <SkewedClock />}
        <button type="button" className={styles.channelsBtn} onClick={toggleDrawer}>
          <ChartLine size={12} /> Channels
          {drawerOpen ? <CaretDown size={10} /> : <CaretUp size={10} />}
        </button>
      </div>
      {drawerOpen && <ChannelsDrawer />}
    </div>
  );
}
