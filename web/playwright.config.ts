import { defineConfig, devices } from "@playwright/test";

// Builds the site and serves it with `vite preview`, then runs the smoke test
// in Chromium. Requires the WebAssembly module (npm run build:wasm) first.
export default defineConfig({
  testDir: "tests/e2e",
  timeout: 30_000,
  use: { baseURL: "http://localhost:4173" },
  projects: [{ name: "chromium", use: { ...devices["Desktop Chrome"] } }],
  webServer: {
    command: "npm run build && npm run preview -- --port 4173 --strictPort",
    url: "http://localhost:4173",
    reuseExistingServer: !process.env.CI,
    timeout: 120_000,
  },
});
