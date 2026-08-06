import { useEffect, useState } from 'react';

import { Moon, Sun } from '@/components/common/Icon';
import { DataSourcesBadge } from '@/components/header/DataSourcesBadge';
import styles from '@/components/header/HeaderBar.module.css';
import { ModeSwitch } from '@/components/header/ModeSwitch';
import { VehicleSelector } from '@/components/header/VehicleSelector';
import { fmtClockZ } from '@/lib/format';
import { useStore } from '@/store';

function UtcClock() {
  const [nowMs, setNowMs] = useState(() => Date.now());

  useEffect(() => {
    const id = window.setInterval(() => {
      setNowMs(Date.now());
    }, 1000);
    return () => {
      window.clearInterval(id);
    };
  }, []);

  return <span className={styles.clock}>{fmtClockZ(nowMs)}</span>;
}

export function HeaderBar() {
  const theme = useStore((state) => state.theme);
  const toggleTheme = useStore((state) => state.toggleTheme);

  return (
    <header className={styles.header}>
      <span className={styles.wordmark}>AEGIS</span>
      <VehicleSelector />
      <ModeSwitch />
      <span className={styles.spacer} />
      <DataSourcesBadge />
      <button
        type="button"
        className={styles.themeToggle}
        aria-label="Toggle theme"
        onClick={toggleTheme}
      >
        {theme === 'dark' ? <Sun size={16} /> : <Moon size={16} />}
      </button>
      <UtcClock />
    </header>
  );
}
