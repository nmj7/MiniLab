/// <reference types="vitest" />
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// base "./" makes the built site work from any path, e.g. a GitHub Pages
// project page at /minilab/.
export default defineConfig({
  base: "./",
  plugins: [react()],
  build: {
    // Plotly (~1.1 MB) is its own lazily loaded chunk, fetched on the first plot.
    chunkSizeWarningLimit: 1200,
  },
  test: {
    include: ["tests/unit/**/*.test.ts"],
    environment: "node",
  },
});
