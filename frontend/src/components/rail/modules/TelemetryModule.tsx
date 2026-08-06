import styles from '@/components/rail/modules/TelemetryModule.module.css';
import { fmtAge, fmtAngle2, fmtCoord, fmtHeading, fmtMeters1, fmtSpeed } from '@/lib/format';
import { telemetryBus, useTelemetry } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';

const EM_DASH = '—';

interface Cell {
  label: string;
  value: string;
  unit: string;
  stale?: boolean;
}

function ageCell(ageMs: number | null): Cell {
  if (ageMs === null) {
    return { label: 'Nav age', value: EM_DASH, unit: 's', stale: true };
  }
  return { label: 'Nav age', value: fmtAge(ageMs / 1000).replace(/ s$/, ''), unit: 's' };
}

export function TelemetryModule({ bus = telemetryBus }: { bus?: TelemetryBus }) {
  useTelemetry(bus);
  const pose = bus.latestPose;
  const sog = bus.latestChannel('sog')?.v ?? null;

  const cells: Cell[] = [
    { label: 'Latitude', value: fmtCoord(pose.lat), unit: '°' },
    { label: 'Longitude', value: fmtCoord(pose.lon), unit: '°' },
    { label: 'Heading', value: fmtHeading(pose.hdgTrue), unit: '°T' },
    { label: 'Speed (SOG)', value: fmtSpeed(sog), unit: 'm/s' },
    { label: 'Depth', value: fmtMeters1(pose.depth), unit: 'm' },
    { label: 'Alt above floor', value: fmtMeters1(pose.alt), unit: 'm' },
    { label: 'Roll', value: fmtAngle2(pose.roll), unit: '°' },
    { label: 'Pitch', value: fmtAngle2(pose.pitch), unit: '°' },
    ageCell(pose.ageMs),
  ];

  return (
    <div className={styles.grid}>
      {cells.map((cell) => (
        <div key={cell.label} className={styles.cell}>
          <span className={styles.label}>{cell.label}</span>
          <span className={cell.stale === true ? `${styles.value} ${styles.stale}` : styles.value}>
            {cell.value}
            <span className={styles.unit}>{cell.unit}</span>
          </span>
        </div>
      ))}
    </div>
  );
}
