import { CaretLeft, SidebarSimple } from '@/components/common/Icon';
import styles from '@/components/rail/RailToggle.module.css';
import { useStore } from '@/store';

export function RailToggle() {
  const railOpen = useStore((state) => state.railOpen);
  const toggleRail = useStore((state) => state.toggleRail);

  return (
    <button
      type="button"
      className={styles.toggle}
      title="Show / hide panels"
      aria-label="Show / hide panels"
      onClick={toggleRail}
    >
      {railOpen ? <SidebarSimple size={14} /> : <CaretLeft size={14} />}
    </button>
  );
}
