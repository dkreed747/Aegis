import { ModuleCard } from '@/components/rail/ModuleCard';
import styles from '@/components/rail/Rail.module.css';
import { MODULES } from '@/registry/modules';

export function Rail() {
  return (
    <div className={styles.rail}>
      {MODULES.map((def) => (
        <ModuleCard key={def.key} def={def} />
      ))}
    </div>
  );
}
