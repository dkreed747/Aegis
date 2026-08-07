import styles from '@/components/common/CommsBanner.module.css';
import { fmtElapsed } from '@/lib/format';
import { useNowMs } from '@/lib/useNowMs';
import { useStore } from '@/store';

// role="alert" and no auto-dismiss: a dropout is a standing condition, not a
// notification. Toast is wrong for this on both counts.
export function CommsBanner() {
  const connState = useStore((state) => state.connState);
  const offlineSinceMs = useStore((state) => state.offlineSinceMs);
  const lastContactMs = useStore((state) => state.lastContactMs);
  const offline = connState === 'offline';
  const nowMs = useNowMs(offline);

  if (!offline) {
    return null;
  }

  return (
    <div className={styles.banner} role="alert" data-testid="comms-banner">
      <span className={styles.dot} />
      <span className={styles.headline}>NO COMMS</span>
      <span className={styles.detail}>
        {offlineSinceMs === null
          ? 'link down'
          : `link down T+${fmtElapsed(nowMs - offlineSinceMs)}`}
      </span>
      <span className={styles.detail}>
        {lastContactMs === null
          ? 'no data this session'
          : `last contact ${fmtElapsed(nowMs - lastContactMs)} ago`}
      </span>
      <span className={styles.note}>Displayed values are the last received.</span>
    </div>
  );
}
