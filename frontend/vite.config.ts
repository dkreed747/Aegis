import { fileURLToPath, URL } from 'node:url';

import react from '@vitejs/plugin-react';
import { defineConfig } from 'vitest/config';

export default defineConfig({
  plugins: [react()],
  resolve: {
    alias: {
      '@': fileURLToPath(new URL('./src', import.meta.url)),
    },
  },
  server: {
    proxy: {
      '/api': {
        target: 'http://127.0.0.1:8420',
        changeOrigin: true,
        timeout: 0,
        proxyTimeout: 0,
        headers: { 'Accept-Encoding': 'identity' },
      },
    },
  },
  build: {
    outDir: 'dist',
    sourcemap: true,
    target: 'es2022',
    rollupOptions: {
      output: {
        manualChunks: (id: string) =>
          id.includes('node_modules/three')
            ? 'three'
            : id.includes('node_modules/maplibre-gl')
              ? 'maplibre'
              : undefined,
      },
    },
  },
  test: {
    environment: 'jsdom',
    setupFiles: ['./tests/setup/vitest.setup.ts'],
    include: ['src/**/*.test.{ts,tsx}'],
    globals: true,
    alias: [
      {
        find: /^maplibre-gl$/,
        replacement: fileURLToPath(new URL('./tests/setup/maplibre-gl-mock.ts', import.meta.url)),
      },
      {
        find: /^uplot$/,
        replacement: fileURLToPath(new URL('./tests/setup/uplot-mock.ts', import.meta.url)),
      },
      {
        find: /^three$/,
        replacement: fileURLToPath(new URL('./tests/setup/three-mock.ts', import.meta.url)),
      },
      {
        find: /^three\/examples\/jsm\/controls\/OrbitControls\.js$/,
        replacement: fileURLToPath(
          new URL('./tests/setup/orbit-controls-mock.ts', import.meta.url),
        ),
      },
    ],
  },
});
