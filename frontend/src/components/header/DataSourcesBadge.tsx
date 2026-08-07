import { CaretDown } from '@/components/common/Icon';
import styles from '@/components/header/DataSourcesBadge.module.css';
import { DataSourcesPopover } from '@/components/header/DataSourcesPopover';
import { joinDataSources, summarizeDataSources } from '@/registry/dataSources';
import { useStore } from '@/store';

const EM_DASH = '—';

function dotClass(fresh: number, total: number): string {
  if (total > 0 && fresh === total) {
    return styles.dotGreen ?? '';
  }
  if (total > 0 && fresh >= total / 2) {
    return styles.dotAmber ?? '';
  }
  return styles.dotRed ?? '';
}

export function DataSourcesBadge() {
  const config = useStore((state) => state.config);
  const health = useStore((state) => state.health);
  const connState = useStore((state) => state.connState);
  const popover = useStore((state) => state.popover);
  const setPopover = useStore((state) => state.setPopover);
  const open = popover === 'health';

  // Health events stop arriving when the link drops, so the last counts would
  // otherwise sit there green for the whole outage.
  const offline = connState === 'offline';
  const summary = summarizeDataSources(joinDataSources(config?.topics, health?.topics));
  const known = !offline && health !== null;

  return (
    <>
      <button
        type="button"
        data-pop="health"
        className={styles.badge}
        aria-label="Data sources"
        onClick={() => {
          setPopover(open ? null : 'health');
        }}
      >
        <span
          className={`${styles.dot ?? ''} ${known ? dotClass(summary.fresh, summary.total) : (styles.dotRed ?? '')}`}
        />
        <span className={styles.count}>
          {known
            ? `${String(summary.fresh)} / ${String(summary.total)} sources`
            : `${EM_DASH} / ${EM_DASH} sources`}
        </span>
        <span className={styles.caret}>
          <CaretDown size={10} />
        </span>
      </button>
      {open && <DataSourcesPopover />}
    </>
  );
}
