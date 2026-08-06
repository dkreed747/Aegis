import { useEffect } from 'react';

import styles from '@/App.module.css';
import { GlobalHotkeys } from '@/components/common/GlobalHotkeys';
import { Toast } from '@/components/common/Toast';
import { HeaderBar } from '@/components/header/HeaderBar';
import { MapView } from '@/components/map/MapView';
import { Rail } from '@/components/rail/Rail';
import { RailToggle } from '@/components/rail/RailToggle';
import { BottomBar } from '@/components/timeline/BottomBar';
import { WorldExpanded } from '@/components/world/WorldExpanded';
import { useStore } from '@/store';
import { getTransportController } from '@/transport/TransportController';

export default function App() {
  const theme = useStore((state) => state.theme);
  const railOpen = useStore((state) => state.railOpen);
  const worldExpanded = useStore((state) => state.worldExpanded);

  useEffect(() => {
    document.documentElement.dataset.theme = theme;
  }, [theme]);

  useEffect(() => {
    const controller = getTransportController();
    controller.start();
    return () => {
      controller.stop();
    };
  }, []);

  return (
    <div className={styles.aegis}>
      <HeaderBar />
      <main className={styles.mapRegion}>
        <MapView />
        <RailToggle />
        {railOpen && <Rail />}
        {worldExpanded && <WorldExpanded />}
      </main>
      <BottomBar />
      <Toast />
      <GlobalHotkeys />
    </div>
  );
}
