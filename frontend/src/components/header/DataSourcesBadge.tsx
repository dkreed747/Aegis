import { CaretDown } from '@/components/common/Icon';
import styles from '@/components/header/DataSourcesBadge.module.css';
import { DataSourcesPopover } from '@/components/header/DataSourcesPopover';
import { useStore } from '@/store';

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
  const health = useStore((state) => state.health);
  const popover = useStore((state) => state.popover);
  const setPopover = useStore((state) => state.setPopover);
  const fresh = health?.fresh ?? 0;
  const total = health?.total ?? 0;
  const open = popover === 'health';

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
        <span className={`${styles.dot ?? ''} ${dotClass(fresh, total)}`} />
        <span className={styles.count}>
          {health === null ? '— / — sources' : `${String(fresh)} / ${String(total)} sources`}
        </span>
        <span className={styles.caret}>
          <CaretDown size={10} />
        </span>
      </button>
      {open && <DataSourcesPopover />}
    </>
  );
}
