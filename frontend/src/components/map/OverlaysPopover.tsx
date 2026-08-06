import { useEffect, useState } from 'react';

import { CheckSquare, Plus, Square, X } from '@/components/common/Icon';
import { Popover } from '@/components/common/Popover';
import styles from '@/components/map/OverlaysPopover.module.css';
import { serviceNameFromUrl } from '@/lib/tileService';
import { useStore } from '@/store';
import type { OverlayRow } from '@/store/overlaysSlice';

const CHECK_ICON_PX = 15;
const PLUS_ICON_PX = 12;
const REMOVE_ICON_PX = 11;

function useOnline(): boolean {
  const [online, setOnline] = useState(() => navigator.onLine);
  useEffect(() => {
    const sync = (): void => {
      setOnline(navigator.onLine);
    };
    window.addEventListener('online', sync);
    window.addEventListener('offline', sync);
    return () => {
      window.removeEventListener('online', sync);
      window.removeEventListener('offline', sync);
    };
  }, []);
  return online;
}

interface OverlayRowViewProps {
  row: OverlayRow;
  disabled: boolean;
}

function OverlayRowView({ row, disabled }: OverlayRowViewProps) {
  const toggleOverlay = useStore((state) => state.toggleOverlay);
  const removeOverlay = useStore((state) => state.removeOverlay);
  const toggle = (): void => {
    if (!disabled) {
      toggleOverlay(row.id);
    }
  };

  return (
    <div
      role="button"
      tabIndex={disabled ? -1 : 0}
      aria-disabled={disabled}
      className={disabled ? `${styles.row ?? ''} ${styles.rowDisabled ?? ''}` : styles.row}
      data-testid={`overlay-${row.id}`}
      onClick={toggle}
      onKeyDown={(event) => {
        if (event.key === 'Enter' || event.key === ' ') {
          event.preventDefault();
          toggle();
        }
      }}
    >
      <span className={row.on ? styles.check : styles.uncheck}>
        {row.on ? <CheckSquare size={CHECK_ICON_PX} /> : <Square size={CHECK_ICON_PX} />}
      </span>
      <span className={styles.rowBody}>
        <span className={styles.name}>{row.name}</span>
        <span className={styles.source}>{row.source}</span>
      </span>
      <span
        className={`${styles.badge ?? ''} ${row.badge === 'ONLINE' ? (styles.badgeOnline ?? '') : (styles.badgeLocal ?? '')}`}
      >
        {row.badge}
      </span>
      {row.removable && (
        <button
          type="button"
          className={styles.remove}
          title="Remove overlay"
          onClick={(event) => {
            event.stopPropagation();
            removeOverlay(row.id);
          }}
        >
          <X size={REMOVE_ICON_PX} />
        </button>
      )}
    </div>
  );
}

export function OverlaysPopover() {
  const overlays = useStore((state) => state.overlays);
  const addServiceOverlay = useStore((state) => state.addServiceOverlay);
  const showToast = useStore((state) => state.showToast);
  const online = useOnline();
  const [addOpen, setAddOpen] = useState(false);
  const [svcUrl, setSvcUrl] = useState('');
  const [svcAuth, setSvcAuth] = useState('');

  const closeForm = (): void => {
    setAddOpen(false);
    setSvcUrl('');
    setSvcAuth('');
  };

  const submitService = (): void => {
    const url = svcUrl.trim();
    if (url === '') {
      showToast('Enter a tile URL template first');
      return;
    }
    addServiceOverlay({ name: serviceNameFromUrl(url), url, auth: svcAuth });
    closeForm();
  };

  return (
    <Popover pop="layers" className={styles.popover} style={{ position: 'absolute' }}>
      <div className={styles.header}>
        <span className={styles.title}>MAP OVERLAYS</span>
        <span className={online ? styles.online : styles.offline}>
          <span className={online ? styles.onlineDot : styles.offlineDot} />
          {online ? 'online' : 'offline'}
        </span>
      </div>
      {overlays.map((row) => (
        <OverlayRowView key={row.id} row={row} disabled={!online && row.badge === 'ONLINE'} />
      ))}
      <div className={styles.footer}>
        {!addOpen && (
          <>
            <button
              type="button"
              className={styles.addLink}
              onClick={() => {
                setAddOpen(true);
              }}
            >
              <Plus size={PLUS_ICON_PX} /> Add tile service
            </button>
            <div className={styles.hint}>or drop a .tif / .geotiff on the map</div>
          </>
        )}
        {addOpen && (
          <div className={styles.form}>
            <label className={styles.label} htmlFor="overlay-svc-url">
              Tile URL template
            </label>
            <input
              id="overlay-svc-url"
              className={styles.input}
              value={svcUrl}
              placeholder="https://…/{z}/{x}/{y}.png"
              onChange={(event) => {
                setSvcUrl(event.target.value);
              }}
            />
            <label className={styles.label} htmlFor="overlay-svc-auth">
              Auth token / credentials (optional)
            </label>
            <input
              id="overlay-svc-auth"
              type="password"
              className={styles.input}
              value={svcAuth}
              placeholder="key=… or user:pass"
              onChange={(event) => {
                setSvcAuth(event.target.value);
              }}
            />
            <div className={styles.formButtons}>
              <button type="button" className={styles.addButton} onClick={submitService}>
                Add
              </button>
              <button type="button" className={styles.cancelButton} onClick={closeForm}>
                Cancel
              </button>
            </div>
          </div>
        )}
      </div>
    </Popover>
  );
}
