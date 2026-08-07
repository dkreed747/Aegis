import { Popover } from '@/components/common/Popover';
import styles from '@/components/header/DataSourcesPopover.module.css';
import { fmtAge } from '@/lib/format';
import { joinDataSources, summarizeDataSources } from '@/registry/dataSources';
import type { DataSourceRow, DataSourceStatus } from '@/registry/dataSources';
import { useStore } from '@/store';

const MS_PER_S = 1000;

const DOT_CLASS: Record<DataSourceStatus, string> = {
  live: styles.dotGreen ?? '',
  stale: styles.dotRed ?? '',
  qosMismatch: styles.dotRed ?? '',
  awaiting: styles.dotAmber ?? '',
  notProvided: styles.dotGrey ?? '',
  unsupported: styles.dotGrey ?? '',
};

const STATUS_NOTE: Partial<Record<DataSourceStatus, string>> = {
  qosMismatch: 'QoS mismatch',
  awaiting: 'awaiting first sample',
  notProvided: 'not provided',
  unsupported: 'not decoded',
};

function ageCell(row: DataSourceRow) {
  const note = STATUS_NOTE[row.status];
  if (note !== undefined) {
    const cls = row.status === 'qosMismatch' ? styles.noteAlarm : styles.note;
    return <span className={cls}>{note}</span>;
  }
  if (row.ageMs === null) {
    return <span className={styles.note}>—</span>;
  }
  const cls = row.status === 'live' ? styles.age : `${styles.age ?? ''} ${styles.ageStale ?? ''}`;
  return <span className={cls}>{fmtAge(row.ageMs / MS_PER_S)}</span>;
}

export function DataSourcesPopover() {
  const config = useStore((state) => state.config);
  const health = useStore((state) => state.health);
  const rows = joinDataSources(config?.topics, health?.topics);
  const configured = rows.filter((row) => row.configured);
  const summary = summarizeDataSources(rows);

  return (
    <Popover pop="health" className={styles.popover}>
      <div className={styles.header}>
        <span className={styles.title}>DATA SOURCES</span>
        <span className={styles.hint}>age since last sample</span>
      </div>
      <div className={styles.rows}>
        {configured.length === 0 && <div className={styles.emptyRow}>No topics configured</div>}
        {configured.map((row) => (
          <div key={row.id} className={styles.row} data-testid={`source-${row.id}`}>
            <span className={`${styles.dot ?? ''} ${DOT_CLASS[row.status]}`} />
            <span className={styles.topic}>{row.id}</span>
            {ageCell(row)}
          </div>
        ))}
      </div>
      {(summary.others > 0 || summary.notProvided > 0) && (
        <div className={styles.footer} data-testid="sources-others">
          {summary.notProvided > 0 &&
            `${summary.notProvided} not provided by this vehicle, excluded from the count`}
          {summary.notProvided > 0 && summary.others > 0 && ' · '}
          {summary.others > 0 &&
            `${summary.others} other ${summary.others === 1 ? 'topic' : 'topics'} on the bus`}
        </div>
      )}
    </Popover>
  );
}
