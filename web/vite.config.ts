/// <reference types="vitest" />
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// base "./" makes the built site work from any path, e.g. a GitHub Pages
// project page at /minilab/.
export default defineConfig({
  base: "./",
  plugins: [react()],
  test: {
    include: ["tests/unit/**/*.test.ts"],
    environment: "node",
  },
});
