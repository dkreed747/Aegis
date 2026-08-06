import { Stack } from '@/components/common/Icon';
import styles from '@/components/map/OverlaysButton.module.css';
import { OverlaysPopover } from '@/components/map/OverlaysPopover';
import { useStore } from '@/store';

export function OverlaysButton() {
  const popover = useStore((state) => state.popover);
  const setPopover = useStore((state) => state.setPopover);
  const onCount = useStore((state) => state.overlays.filter((row) => row.on).length);
  const open = popover === 'layers';

  return (
    <>
      <button
        type="button"
        data-pop="layers"
        className={styles.button}
        title="Map overlays"
        onClick={() => {
          setPopover(open ? null : 'layers');
        }}
      >
        <Stack size={14} />
        Overlays
        <span className={styles.count}>· {onCount} on</span>
      </button>
      {open && <OverlaysPopover />}
    </>
  );
}
