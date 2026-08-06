import { useEffect, useRef } from 'react';
import type { KeyboardEvent as ReactKeyboardEvent, MouseEvent as ReactMouseEvent } from 'react';

import styles from '@/components/timeline/TimelineBar.module.css';
import { useStore } from '@/store';

const LIVE_SCRUB_TOAST = 'Switch to REPLAY to scrub the timeline';
const KEY_SKIP_PCT = 5;

function pctFromClientX(clientX: number, rect: DOMRect): number {
  if (rect.width <= 0) {
    return 0;
  }
  return ((clientX - rect.left) / rect.width) * 100;
}

export function TimelineBar() {
  const mode = useStore((state) => state.mode);
  const connState = useStore((state) => state.connState);
  const replayAvailable = useStore((state) => state.replayAvailable);
  const playPct = useStore((state) => state.playPct);
  const setPlayPct = useStore((state) => state.setPlayPct);
  const showToast = useStore((state) => state.showToast);
  const detachRef = useRef<(() => void) | null>(null);

  useEffect(
    () => () => {
      detachRef.current?.();
    },
    [],
  );

  const onMouseDown = (e: ReactMouseEvent<HTMLDivElement>) => {
    if (mode === 'live') {
      showToast(LIVE_SCRUB_TOAST);
      return;
    }
    detachRef.current?.();
    const rect = e.currentTarget.getBoundingClientRect();
    setPlayPct(pctFromClientX(e.clientX, rect));
    const onMove = (ev: MouseEvent) => {
      setPlayPct(pctFromClientX(ev.clientX, rect));
    };
    const onUp = () => {
      detachRef.current?.();
    };
    detachRef.current = () => {
      document.removeEventListener('mousemove', onMove);
      document.removeEventListener('mouseup', onUp);
      detachRef.current = null;
    };
    document.addEventListener('mousemove', onMove);
    document.addEventListener('mouseup', onUp);
  };

  const onKeyDown = (e: ReactKeyboardEvent<HTMLDivElement>) => {
    if (mode === 'live') {
      return;
    }
    if (e.key === 'ArrowLeft') {
      e.preventDefault();
      setPlayPct(playPct - KEY_SKIP_PCT);
    } else if (e.key === 'ArrowRight') {
      e.preventDefault();
      setPlayPct(playPct + KEY_SKIP_PCT);
    }
  };

  const live = mode === 'live';
  const hasSession = connState === 'live' || connState === 'stalled';

  return (
    <div
      className={styles.track}
      role="slider"
      tabIndex={0}
      aria-label="Timeline"
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={live ? 100 : Math.round(playPct)}
      aria-disabled={live}
      onMouseDown={onMouseDown}
      onKeyDown={onKeyDown}
    >
      <div className={styles.rail} />
      {live && hasSession && <div className={styles.liveFill} />}
      {live && hasSession && <div className={styles.livePlayhead} />}
      {!live && replayAvailable && (
        <div className={styles.fill} style={{ width: `${String(playPct)}%` }} />
      )}
      {!live && replayAvailable && (
        <div className={styles.playhead} style={{ left: `${String(playPct)}%` }} />
      )}
      {!live && !replayAvailable && (
        <div className={styles.emptyLabel}>No recordings available</div>
      )}
    </div>
  );
}
