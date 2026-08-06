import { useEffect, useRef } from 'react';

import styles from '@/components/map/CursorPill.module.css';
import type { GeoPoint, MapLibreMap } from '@/components/map/MapLibreMap';
import { fmtCoord } from '@/lib/format';
import { gridStepMeters } from '@/lib/gridStep';

export interface CursorPillProps {
  map: MapLibreMap;
}

export function CursorPill({ map }: CursorPillProps) {
  const pillRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    let cursor: GeoPoint | null = null;
    const update = (): void => {
      const pill = pillRef.current;
      if (pill === null) {
        return;
      }
      const stepM = gridStepMeters(map.metersPerPixel());
      pill.textContent = `${fmtCoord(cursor?.lat)}, ${fmtCoord(cursor?.lon)} · grid ${stepM.toFixed(1)} m`;
    };
    update();
    const offMouse = map.onMouseMove((x, y) => {
      cursor = map.unproject(x, y);
      update();
    });
    const offMove = map.on('move', update);
    return () => {
      offMouse();
      offMove();
    };
  }, [map]);

  return <div ref={pillRef} className={styles.pill} />;
}
