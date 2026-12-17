import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

export default defineConfig({
  root: 'public',
  plugins: [react()],
  build: {
    outDir: '../build/renderer',
    target: 'ES2020',
  },
  server: {
    port: 5173,
  },
});
