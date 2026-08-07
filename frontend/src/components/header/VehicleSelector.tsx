import { Popover } from '@/components/common/Popover';
import { CaretDown } from '@/components/common/Icon';
import styles from '@/components/header/VehicleSelector.module.css';
import { useStore } from '@/store';
import { getTransportController } from '@/transport/TransportController';
import type { VehicleRow, VehicleStatus } from '@/transport/wire';

const STATUS_CLASS: Record<VehicleStatus, string> = {
  ACTIVE: styles.active ?? '',
  STALE: styles.stale ?? '',
  OFFLINE: styles.offline ?? '',
};

export function VehicleSelector() {
  const vehicles = useStore((state) => state.vehicles);
  const selectedId = useStore((state) => state.selectedVehicleId);
  const popover = useStore((state) => state.popover);
  const setPopover = useStore((state) => state.setPopover);
  const showToast = useStore((state) => state.showToast);
  // The vehicle list stops refreshing when the link drops; holding the last
  // statuses would claim the fleet is healthy while we cannot see any of it.
  const offline = useStore((state) => state.connState === 'offline');

  const selected = vehicles.find((v) => v.id === selectedId);
  const open = popover === 'veh';
  const statusClass = (status: VehicleStatus) =>
    offline ? (styles.unknown ?? '') : STATUS_CLASS[status];

  const pick = (vehicle: VehicleRow) => {
    setPopover(null);
    if (vehicle.status === 'OFFLINE') {
      showToast(`${vehicle.name} has no live telemetry`);
    }
    getTransportController().selectVehicle(vehicle.id);
  };

  return (
    <>
      <button
        type="button"
        data-pop="veh"
        className={styles.trigger}
        onClick={() => {
          setPopover(open ? null : 'veh');
        }}
      >
        {selected?.name ?? 'No vehicle'} <CaretDown size={10} />
      </button>
      {open && (
        <Popover pop="veh" className={styles.popover}>
          {vehicles.length === 0 && <div className={styles.empty}>No vehicles reported</div>}
          {vehicles.map((vehicle) => (
            <button
              key={vehicle.id}
              type="button"
              className={
                vehicle.id === selectedId ? `${styles.row} ${styles.rowSelected}` : styles.row
              }
              onClick={() => {
                pick(vehicle);
              }}
            >
              <span
                className={`${styles.dot} ${statusClass(vehicle.status)}`}
                style={{ background: 'currentcolor' }}
              />
              <span className={styles.name}>{vehicle.name}</span>
              <span className={`${styles.status} ${statusClass(vehicle.status)}`}>
                {offline ? 'NO COMMS' : vehicle.status}
              </span>
            </button>
          ))}
        </Popover>
      )}
    </>
  );
}
