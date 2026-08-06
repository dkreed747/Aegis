import { StatusWord } from '@/components/common/StatusWord';
import styles from '@/components/rail/modules/ZonesModule.module.css';
import { fmtElevation } from '@/lib/format';
import type { Elevation } from '@/lib/format';
import { zoneStatus } from '@/lib/mission';
import { useStore } from '@/store';

const EM_DASH = '—';

function elevationText(elevation: Elevation | undefined): string {
  return elevation === undefined ? EM_DASH : fmtElevation(elevation);
}

export function ZonesModule() {
  const features = useStore((state) => state.features);
  const selectedZone = useStore((state) => state.selectedZone);
  const setSelectedZone = useStore((state) => state.setSelectedZone);

  const zones = features.filter((f) => f.kindId === 'conditional');
  if (zones.length === 0) {
    return <div className={styles.empty}>No zones reported</div>;
  }

  return (
    <div className={styles.list}>
      {zones.map((zone) => {
        const status = zoneStatus(zone);
        const selected = zone.id === selectedZone;
        return (
          <button
            key={zone.id}
            type="button"
            className={selected ? `${styles.row} ${styles.rowSelected}` : styles.row}
            onClick={() => {
              setSelectedZone(selected ? null : zone.id);
            }}
          >
            <span className={styles.head}>
              <span className={styles.name}>{zone.label}</span>
              <span className={styles.type}>
                <StatusWord word={status.word} tone={status.tone} />
              </span>
            </span>
            <span className={styles.elev}>
              <span>Ceiling {elevationText(zone.ceiling)}</span>
              <span>Floor {elevationText(zone.floor)}</span>
            </span>
          </button>
        );
      })}
    </div>
  );
}
