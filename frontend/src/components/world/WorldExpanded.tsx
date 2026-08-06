import { ArrowsIn } from '@/components/common/Icon';
import styles from '@/components/world/WorldExpanded.module.css';
import { WorldSceneHost } from '@/components/world/WorldSceneHost';
import { useStore } from '@/store';

// Inset overlay over the map region (mock overrides the README's
// near-fullscreen backdrop): absolute inset 12px at z-index 25.
export function WorldExpanded() {
  const setWorldExpanded = useStore((state) => state.setWorldExpanded);

  return (
    <div className={styles.overlay} data-testid="world-expanded">
      <div className={styles.header}>
        <span className={styles.title}>WORLD VIEW · 3D</span>
        <span className={styles.hint}>drag to orbit · scroll to zoom</span>
        <span className={styles.spacer} />
        <button
          type="button"
          className={styles.closeBtn}
          title="Close"
          onClick={() => {
            setWorldExpanded(false);
          }}
        >
          <ArrowsIn size={12} />
        </button>
      </div>
      <div className={styles.body}>
        <WorldSceneHost slot="expanded" />
      </div>
    </div>
  );
}
