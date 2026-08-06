import { useEffect, useState } from 'react';

import styles from '@/App.module.css';
import { Moon, Sun } from '@/components/common/Icon';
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

export default function App() {
  const theme = useStore((state) => state.theme);
  const toggleTheme = useStore((state) => state.toggleTheme);

  useEffect(() => {
    document.documentElement.dataset.theme = theme;
  }, [theme]);

  return (
    <div className={styles.aegis}>
      <header className={styles.header}>
        <span className={styles.wordmark}>AEGIS</span>
        <span className={styles.spacer} />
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
      <main className={styles.map} />
      <footer className={styles.bottomBar} />
    </div>
  );
}
