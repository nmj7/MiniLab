// The header corgi: it walks, it tells a fact when clicked, and it stays out
// of the way of the header buttons and the narrow layout.
import { expect, test } from "@playwright/test";

test("the corgi walks and tells a fact when clicked", async ({ page }) => {
  await page.goto("/");
  const corgi = page.getByRole("button", { name: /Corgi/ });
  await expect(corgi).toBeVisible();

  const start = await corgi.boundingBox();
  await page.waitForTimeout(800);
  const later = await corgi.boundingBox();
  expect(later!.x).not.toBe(start!.x);

  await corgi.click();
  const bubble = page.locator(".corgi-bubble");
  await expect(bubble).toBeVisible();
  await expect(bubble).toContainText(/C\+\+|MATLAB/);

  // The bubble never blocks clicks on the page underneath.
  await expect(bubble).toHaveCSS("pointer-events", "none");
});

test("the corgi stays still with reduced motion", async ({ page }) => {
  await page.emulateMedia({ reducedMotion: "reduce" });
  await page.goto("/");
  const corgi = page.getByRole("button", { name: /Corgi/ });
  const start = await corgi.boundingBox();
  await page.waitForTimeout(800);
  expect((await corgi.boundingBox())!.x).toBe(start!.x);
  await corgi.click();
  await expect(page.locator(".corgi-bubble")).toBeVisible();
});

test("the corgi is hidden in the narrow layout", async ({ page }) => {
  await page.setViewportSize({ width: 600, height: 800 });
  await page.goto("/");
  await expect(page.getByLabel("Command input")).toBeVisible();
  await expect(page.getByRole("button", { name: /Corgi/ })).toHaveCount(0);
});
