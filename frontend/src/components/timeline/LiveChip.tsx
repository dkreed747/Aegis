import styles from '@/components/timeline/LiveChip.module.css';
import type { ConnState } from '@/transport/ConnectionMachine';

export function LiveChip({ connState }: { connState: ConnState }) {
  if (connState === 'live') {
    return (
      <span className={`${styles.chip} ${styles.live}`}>
        <span className={`${styles.dot} ${styles.pulse}`} />
        LIVE
      </span>
    );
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
