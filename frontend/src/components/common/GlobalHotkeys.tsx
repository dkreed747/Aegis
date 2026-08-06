import { useEffect } from 'react';

import { useStore } from '@/store';

export function GlobalHotkeys() {
  const setPopover = useStore((state) => state.setPopover);

  useEffect(() => {
    const onMouseDown = (e: MouseEvent) => {
      const target = e.target;
      if (!(target instanceof Element) || target.closest('[data-pop]') === null) {
        setPopover(null);
      }
    };
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        // Design ordering: the expanded 3D overlay closes first, popovers after.
        const state = useStore.getState();
        if (state.worldExpanded) {
          state.setWorldExpanded(false);
          return;
        }
        setPopover(null);
      }
    };
    document.addEventListener('mousedown', onMouseDown);
    document.addEventListener('keydown', onKeyDown);
    return () => {
      document.removeEventListener('mousedown', onMouseDown);
      document.removeEventListener('keydown', onKeyDown);
    };
  }, [setPopover]);

  return null;
}
