import { FileArrowDown } from '@/components/common/Icon';
import styles from '@/components/map/DropTarget.module.css';

const ICON_PX = 20;

export function DropTarget() {
  return (
    <div className={styles.target} data-testid="map-drop-target">
      <div className={styles.card}>
        <span className={styles.icon}>
          <FileArrowDown size={ICON_PX} />
        </span>
        Drop GeoTIFF to add map overlay
      </div>
    </div>
  );
}
