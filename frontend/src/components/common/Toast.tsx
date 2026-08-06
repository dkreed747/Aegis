import { useEffect } from 'react';

import styles from '@/components/common/Toast.module.css';
import { useStore } from '@/store';

const TOAST_DISMISS_MS = 2400;

export function Toast() {
  const toast = useStore((state) => state.toast);
  const clearToast = useStore((state) => state.clearToast);

  useEffect(() => {
    if (toast === null) {
      return;
    }
    const id = window.setTimeout(clearToast, TOAST_DISMISS_MS);
    return () => {
      window.clearTimeout(id);
    };
  }, [toast, clearToast]);

  if (toast === null) {
    return null;
  }
  return (
    <div key={toast.id} className={styles.toast} role="status">
      {toast.text}
    </div>
  );
}
