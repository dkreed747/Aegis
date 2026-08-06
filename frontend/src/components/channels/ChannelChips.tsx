import styles from '@/components/channels/ChannelChips.module.css';
import { useStore } from '@/store';
import { channelColor } from '@/theme/themes';

export function ChannelChips() {
  const hello = useStore((state) => state.hello);
  const config = useStore((state) => state.config);
  const chan = useStore((state) => state.chan);
  const toggleChan = useStore((state) => state.toggleChan);

  const channelOrder = hello?.channelOrder ?? [];

  return (
    <div className={styles.row}>
      {channelOrder.map((id) => {
        const active = chan[id] ?? false;
        const label = config?.channels.find((channel) => channel.id === id)?.label ?? id;
        return (
          <button
            key={id}
            type="button"
            className={active ? `${styles.chip} ${styles.active}` : styles.chip}
            onClick={() => {
              toggleChan(id);
            }}
          >
            <span
              className={styles.swatch}
              style={active ? { background: channelColor(id) } : undefined}
            />
            {label}
          </button>
        );
      })}
    </div>
  );
}
