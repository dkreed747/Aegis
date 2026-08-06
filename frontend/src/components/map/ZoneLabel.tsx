import { useEffect, useMemo, useRef } from 'react';

import type { MapLibreMap } from '@/components/map/MapLibreMap';
import styles from '@/components/map/ZoneLabel.module.css';
import { featureLabelAnchor, largestShapeRing } from '@/geo/labelAnchor';
import { useStore } from '@/store';

const SMALL_ZONE_PX = 180;
const LARGE_ZONE_PX = 360;

function fontSizeFor(diagonalPx: number): number {
  if (diagonalPx >= LARGE_ZONE_PX) {
    return 17;
  }
  return diagonalPx >= SMALL_ZONE_PX ? 16 : 15;
}

function toneClass(styleHint: string): string {
  if (styleHint === 'keepIn') {
    return styles.keepIn ?? '';
  }
  return styleHint === 'keepOut' ? (styles.keepOut ?? '') : (styles.neutral ?? '');
}

export function ZoneLabel({ map }: { map: MapLibreMap }) {
  const features = useStore((state) => state.features);
  const selectedZone = useStore((state) => state.selectedZone);
  const textRef = useRef<SVGTextElement | null>(null);

  const feature = useMemo(
    () => (selectedZone === null ? null : (features.find((f) => f.id === selectedZone) ?? null)),
    [features, selectedZone],
  );
  const anchor = useMemo(() => (feature === null ? null : featureLabelAnchor(feature)), [feature]);
  const ring = useMemo(() => (feature === null ? null : largestShapeRing(feature)), [feature]);

  useEffect(() => {
    if (feature === null || anchor === null) {
      return undefined;
    }
    const sync = (): void => {
      const node = textRef.current;
      if (node === null) {
        return;
      }
      const p = map.project(anchor);
      node.setAttribute('x', String(p.x));
      node.setAttribute('y', String(p.y));
      let diagonalPx = 0;
      if (ring !== null && ring.length > 0) {
        let minX = Infinity;
        let minY = Infinity;
        let maxX = -Infinity;
        let maxY = -Infinity;
        for (const point of ring) {
          const s = map.project({ lat: point[1], lon: point[0] });
          minX = Math.min(minX, s.x);
          minY = Math.min(minY, s.y);
          maxX = Math.max(maxX, s.x);
          maxY = Math.max(maxY, s.y);
        }
        diagonalPx = Math.hypot(maxX - minX, maxY - minY);
      }
      node.setAttribute('font-size', String(fontSizeFor(diagonalPx)));
    };
    const offRender = map.on('render', sync);
    sync();
    return offRender;
  }, [map, feature, anchor, ring]);

  if (feature === null || anchor === null) {
    return null;
  }
  return (
    <text
      ref={textRef}
      className={`${styles.label} ${toneClass(feature.styleHint)}`}
      data-testid="zone-label"
    >
      {feature.label.toUpperCase()}
    </text>
  );
}
