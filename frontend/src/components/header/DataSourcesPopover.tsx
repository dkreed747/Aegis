import { Popover } from '@/components/common/Popover';
import styles from '@/components/header/DataSourcesPopover.module.css';
import { fmtAge } from '@/lib/format';
import { joinDataSources } from '@/registry/dataSources';
import type { DataSourceRow } from '@/registry/dataSources';
import { useStore } from '@/store';

const EM_DASH = '—';
const MS_PER_S = 1000;

function ageCell(row: DataSourceRow) {
  if (row.unsupported) {
    return <span className={styles.notDecoded}>not decoded</span>;
  }
  if (row.neverSeen || row.ageMs === null) {
    return <span className={styles.ageNever}>{EM_DASH}</span>;
  }
  const cls = row.stale ? `${styles.age ?? ''} ${styles.ageStale ?? ''}` : styles.age;
  return <span className={cls}>{fmtAge(row.ageMs / MS_PER_S)}</span>;
}

export function DataSourcesPopover() {
  const config = useStore((state) => state.config);
  const health = useStore((state) => state.health);
  const rows = joinDataSources(config?.topics, health?.topics);

  return (
    <Popover pop="health" className={styles.popover}>
      <div className={styles.header}>
        <span className={styles.title}>DATA SOURCES</span>
        <span className={styles.hint}>age since last sample</span>
      </div>
      <div className={styles.rows}>
        {rows.length === 0 && <div className={styles.emptyRow}>No topics configured</div>}
        {rows.map((row) => (
          <div
            key={row.id}
            className={
              row.configured ? styles.row : `${styles.row ?? ''} ${styles.unconfigured ?? ''}`
            }
            data-testid={`source-${row.id}`}
          >
            <span
              className={`${styles.dot ?? ''} ${row.live ? (styles.dotGreen ?? '') : (styles.dotRed ?? '')}`}
            />
            <span className={styles.topic}>{row.id}</span>
            {ageCell(row)}
          </div>
        ))}
      </div>
    </Popover>
  );
}
