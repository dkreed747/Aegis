import { useEffect, useState } from 'react';

import { StatusWord } from '@/components/common/StatusWord';
import styles from '@/components/rail/modules/ObjectiveModule.module.css';
import { fmtEtaZ, fmtWaypointPos } from '@/lib/format';
import {
  objectiveKindLabel,
  objectiveProgress,
  objectiveShortName,
  objectiveStatusTone,
} from '@/lib/mission';
import { useStore } from '@/store';
import type { PointShape, WireFeature, WireObjective } from '@/transport/wire';

const EM_DASH = '—';
const PERCENT = 100;

function waypointFeature(
  objective: WireObjective,
  features: readonly WireFeature[],
): WireFeature | null {
  if (objective.featureId !== undefined) {
    const linked = features.find((f) => f.id === objective.featureId);
    if (linked !== undefined) {
      return linked;
    }
  }
  return features.find((f) => f.kindId === 'objective') ?? null;
}

const PROGRESS_REFRESH_MS = 1000;

export function ObjectiveModule({ nowMs }: { nowMs?: number }) {
  const objective = useStore((state) => state.objective);
  const features = useStore((state) => state.features);
  const clockSkewMs = useStore((state) => state.clockSkewMs);
  const [wallMs, setWallMs] = useState(() => Date.now());

  useEffect(() => {
    const id = window.setInterval(() => {
      setWallMs(Date.now());
    }, PROGRESS_REFRESH_MS);
    return () => {
      window.clearInterval(id);
    };
  }, []);

  if (objective === null) {
    return <div className={styles.empty}>No active objective</div>;
  }

  const now = nowMs ?? wallMs + clockSkewMs;
  const progress = objectiveProgress(objective, now);
  const eta = objective.endMs === undefined ? EM_DASH : fmtEtaZ(objective.endMs);
  // Waypoint ETAs land with backend M6; until then the list is label + position only.
  const waypoints =
    waypointFeature(objective, features)?.shapes.filter(
      (shape): shape is PointShape => shape.type === 'point',
    ) ?? [];

  return (
    <div>
      <div className={styles.titleRow}>
        <span className={styles.title}>
          {objectiveKindLabel(objective)} · {objectiveShortName(objective)}
        </span>
        <span className={styles.status}>
          <StatusWord word={objective.state} tone={objectiveStatusTone(objective.state)} />
        </span>
      </div>
      {progress !== null && (
        <div className={styles.track} data-testid="objective-progress-track">
          <div
            className={styles.fill}
            data-testid="objective-progress-fill"
            style={{ width: `${String(progress * PERCENT)}%` }}
          />
        </div>
      )}
      <div className={styles.metaRow}>
        <span>{objective.feedback === '' ? objective.state : objective.feedback}</span>
        <span>ETA {eta}</span>
      </div>
      {waypoints.length > 0 && (
        <div className={styles.waypoints}>
          {waypoints.map((wp, i) => (
            <div key={wp.label ?? String(i)} className={styles.wpRow}>
              <span className={styles.wpId}>{wp.label ?? `WP${String(i + 1)}`}</span>
              <span className={styles.wpPos}>{fmtWaypointPos(wp.position[0], wp.position[1])}</span>
            </div>
          ))}
        </div>
      )}
    </div>
  );
}
