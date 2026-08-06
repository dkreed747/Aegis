import { StatusWord } from '@/components/common/StatusWord';
import styles from '@/components/rail/modules/PayloadsModule.module.css';
import { payloadDisplayName, payloadStatusTone } from '@/lib/mission';
import { useStore } from '@/store';

const EM_DASH = '—';

export function PayloadsModule() {
  const payloads = useStore((state) => state.payloads);

  if (payloads.length === 0) {
    return <div className={styles.empty}>No payloads reported</div>;
  }

  return (
    <div className={styles.list}>
      {payloads.map((payload) => (
        <div key={payload.id} className={styles.payload}>
          <div className={styles.head}>
            <span className={styles.name}>{payloadDisplayName(payload)}</span>
            <span className={styles.status}>
              <StatusWord word={payload.state} tone={payloadStatusTone(payload.state)} />
            </span>
          </div>
          <div className={styles.grid}>
            <div className={styles.cell}>
              <span className={styles.k}>State</span>
              <span className={styles.v}>{payload.state}</span>
            </div>
            <div className={styles.cell}>
              <span className={styles.k}>Auto-off</span>
              <span className={styles.v}>{payload.autoOffMode ?? EM_DASH}</span>
            </div>
            <div className={`${styles.cell ?? ''} ${styles.wide ?? ''}`}>
              <span className={styles.k}>Config</span>
              <span className={`${styles.v ?? ''} ${styles.mono ?? ''}`}>
                {payload.name ?? EM_DASH}
              </span>
            </div>
          </div>
        </div>
      ))}
    </div>
  );
}
