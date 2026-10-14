// The spec's smoke test: load the page, run `A = [1 2; 3 4]`, and check the
// workspace shows A as 2x2.
import { expect, test } from "@playwright/test";

test("runs a command and shows the variable in the workspace", async ({ page }) => {
  await page.goto("/");

  const input = page.getByLabel("Command input");
  await expect(page.getByText("Type a command and press Enter")).toBeVisible();  // engine loaded
  await expect(input).toBeFocused();

  await input.fill("A = [1 2; 3 4]");
  await input.press("Enter");

  const row = page.getByTestId("variable-A");
  await expect(row).toBeVisible();
  await expect(row.locator(".size-cell")).toHaveText("2x2");
  await expect(page.getByRole("log")).toContainText("A =\n     1     2\n     3     4");
});
