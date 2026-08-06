import styles from '@/components/header/ModeSwitch.module.css';
import { useStore } from '@/store';
import type { ConsoleMode } from '@/store/uiSlice';
import { getTransportController } from '@/transport/TransportController';

const MODES: { mode: ConsoleMode; label: string }[] = [
  { mode: 'live', label: 'LIVE' },
  { mode: 'replay', label: 'REPLAY' },
];

export function ModeSwitch() {
  const mode = useStore((state) => state.mode);

  return (
    <div className={styles.group}>
      {MODES.map((entry) => (
        <button
          key={entry.mode}
          type="button"
          className={entry.mode === mode ? `${styles.segment} ${styles.segmentOn}` : styles.segment}
          onClick={() => {
            getTransportController().setMode(entry.mode);
          }}
        >
          {entry.label}
        </button>
      ))}
    </div>
  );
}
