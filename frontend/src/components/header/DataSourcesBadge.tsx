import { CaretDown } from '@/components/common/Icon';
import styles from '@/components/header/DataSourcesBadge.module.css';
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
  const fresh = health?.fresh ?? 0;
  const total = health?.total ?? 0;

  // Popover arrives with FE-3; the badge is display-only until then.
  return (
    <button type="button" className={styles.badge} aria-label="Data sources">
      <span className={`${styles.dot} ${dotClass(fresh, total)}`} />
      <span className={styles.count}>
        {health === null ? '— / — sources' : `${fresh} / ${total} sources`}
      </span>
      <span className={styles.caret}>
        <CaretDown size={10} />
      </span>
    </button>
  );
}
