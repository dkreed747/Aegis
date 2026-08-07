import styles from '@/components/timeline/LiveChip.module.css';
import { fmtElapsed } from '@/lib/format';
import { useNowMs } from '@/lib/useNowMs';
import { useStore } from '@/store';
import type { ConnState } from '@/transport/ConnectionMachine';

function OfflineChip() {
  const offlineSinceMs = useStore((state) => state.offlineSinceMs);
  const nowMs = useNowMs();

  return (
    <span className={`${styles.chip} ${styles.offline}`} data-testid="live-chip-offline">
      <span className={styles.dot} />
      NO COMMS
      {offlineSinceMs !== null && (
        <span className={styles.elapsed}>T+{fmtElapsed(nowMs - offlineSinceMs)}</span>
      )}
    </span>
  );
}

export function LiveChip({ connState }: { connState: ConnState }) {
  if (connState === 'live') {
    return (
      <span className={`${styles.chip} ${styles.live}`}>
        <span className={`${styles.dot} ${styles.pulse}`} />
        LIVE
      </span>
    );
  }
  if (connState === 'offline') {
    return <OfflineChip />;
  }
  if (connState === 'stalled') {
    return (
      <span className={`${styles.chip} ${styles.warn}`}>
        <span className={styles.dot} />
        STALLED
      </span>
    );
  }
  return (
    <span className={`${styles.chip} ${styles.warn}`}>
      <span className={styles.dot} />
      CONNECTING…
    </span>
  );
}
