import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';

import '@/theme/tokens.css';
import '@/theme/base.css';

import App from '@/App';
import { useStore } from '@/store';

document.documentElement.dataset.theme = useStore.getState().theme;
useStore.subscribe((state) => {
  document.documentElement.dataset.theme = state.theme;
});

const rootElement = document.getElementById('root');
if (rootElement === null) {
  throw new Error('#root element missing from index.html');
}

createRoot(rootElement).render(
  <StrictMode>
    <App />
  </StrictMode>,
);
