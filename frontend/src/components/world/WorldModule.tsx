import { ArrowsOut } from '@/components/common/Icon';
import styles from '@/components/world/WorldModule.module.css';
import { WorldSceneHost } from '@/components/world/WorldSceneHost';
import { useStore } from '@/store';

export function WorldModule() {
  const setWorldExpanded = useStore((state) => state.setWorldExpanded);

  return (
    <div className={styles.viewport}>
      <WorldSceneHost slot="card" />
      <button
        type="button"
        className={styles.expandBtn}
        title="Expand 3D view"
        onClick={() => {
          setWorldExpanded(true);
        }}
      >
        <ArrowsOut size={12} />
      </button>
    </div>
  );
}
