import { useEffect, useState } from 'react';

import { ChannelsDrawer } from '@/components/channels/ChannelsDrawer';
import { CaretDown, CaretUp, ChartLine } from '@/components/common/Icon';
import styles from '@/components/timeline/BottomBar.module.css';
import { LiveChip } from '@/components/timeline/LiveChip';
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
  const connState = useStore((state) => state.connState);
  const sessionStartMs = useStore((state) => state.sessionStartMs);
  const drawerOpen = useStore((state) => state.drawerOpen);
  const toggleDrawer = useStore((state) => state.toggleDrawer);

  const hasSession = connState === 'live' || connState === 'stalled';

  return (
    <div className={styles.bar}>
      <div className={styles.row}>
        <LiveChip connState={connState} />
        <span className={styles.timeLabel}>
          {sessionStartMs === null ? EM_DASH : fmtClockZ(sessionStartMs)}
        </span>
        <div className={styles.track}>
          <div className={styles.rail} />
          {hasSession && <div className={styles.fill} />}
          {hasSession && <div className={styles.playhead} />}
        </div>
        <SkewedClock />
        <button type="button" className={styles.channelsBtn} onClick={toggleDrawer}>
          <ChartLine size={12} /> Channels
          {drawerOpen ? <CaretDown size={10} /> : <CaretUp size={10} />}
        </button>
      </div>
      {drawerOpen && <ChannelsDrawer />}
    </div>
  );
}
