import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import tailwindcss from '@tailwindcss/vite';

// publicDir (web/public) is served as-is: it holds solver.worker.js and wasm/.
export default defineConfig({
  plugins: [react(), tailwindcss()],
  build: { chunkSizeWarningLimit: 900 }, // three.js alone is ~700 kB minified
});
