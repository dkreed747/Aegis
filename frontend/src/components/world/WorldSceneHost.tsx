import { useEffect, useRef } from 'react';

import { claimWorldSlot, releaseWorldSlot } from '@/components/world/worldController';
import type { WorldSlot } from '@/components/world/worldController';
import styles from '@/components/world/WorldSceneHost.module.css';

// Both the rail card and the expanded overlay render a host; the singleton
// WorldScene canvas reparents into whichever is active (expanded wins), so
// only one WebGL context ever exists.
export function WorldSceneHost({ slot }: { slot: WorldSlot }) {
  const hostRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    const el = hostRef.current;
    if (el === null) {
      return undefined;
    }
    claimWorldSlot(slot, el);
    return () => {
      releaseWorldSlot(slot);
    };
  }, [slot]);

  return <div ref={hostRef} className={styles.host} data-testid={`world-host-${slot}`} />;
}
