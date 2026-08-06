import { Pause, Play, SkipBack, SkipForward } from '@/components/common/Icon';
import styles from '@/components/timeline/TransportButtons.module.css';
import { useStore } from '@/store';

const SKIP_PCT = 5;

export function TransportButtons() {
  const replayAvailable = useStore((state) => state.replayAvailable);
  const playing = useStore((state) => state.playing);
  const playPct = useStore((state) => state.playPct);
  const setPlayPct = useStore((state) => state.setPlayPct);
  const togglePlaying = useStore((state) => state.togglePlaying);
  const disabled = !replayAvailable;

  return (
    <div className={styles.group}>
      <button
        type="button"
        className={styles.btn}
        title="Back 5%"
        aria-label="Skip back"
        disabled={disabled}
        onClick={() => {
          setPlayPct(playPct - SKIP_PCT);
        }}
      >
        <SkipBack size={11} />
      </button>
      <button
        type="button"
        className={`${styles.btn} ${styles.play}`}
        title="Play / pause"
        aria-label={playing ? 'Pause' : 'Play'}
        disabled={disabled}
        onClick={togglePlaying}
      >
        {playing ? <Pause size={11} /> : <Play size={11} />}
      </button>
      <button
        type="button"
        className={styles.btn}
        title="Forward 5%"
        aria-label="Skip forward"
        disabled={disabled}
        onClick={() => {
          setPlayPct(playPct + SKIP_PCT);
        }}
      >
        <SkipForward size={11} />
      </button>
    </div>
  );
}
