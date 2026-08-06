import { CaretDown, CaretUp } from '@/components/common/Icon';
import styles from '@/components/rail/ModuleCard.module.css';
import type { ModuleDef } from '@/registry/modules';
import { useStore } from '@/store';
import { useTelemetry } from '@/telemetry/TelemetryBus';

export function ModuleCard({ def }: { def: ModuleDef }) {
  const modOpen = useStore((state) => state.modOpen);
  const toggleModule = useStore((state) => state.toggleModule);
  useStore((state) => state.stateSeq);
  useTelemetry();

  const open = modOpen[def.key] ?? def.defaultOpen;
  const { Component } = def;

  return (
    <section className={styles.card}>
      <button
        type="button"
        className={styles.headerBtn}
        onClick={() => {
          toggleModule(def.key, def.defaultOpen);
        }}
      >
        <span className={styles.title}>{def.title}</span>
        {!open && <span className={styles.summary}>{def.computeSummary()}</span>}
        <span className={styles.caret}>
          {open ? <CaretUp size={11} /> : <CaretDown size={11} />}
        </span>
      </button>
      {open && (
        <div className={styles.body}>
          <Component />
        </div>
      )}
    </section>
  );
}
