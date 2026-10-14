// Feature checks for the interface described in the spec: command window
// keys, history, workspace and matrix view, plots, examples, errors, themes
// and the narrow layout.
import { expect, test, type Page } from "@playwright/test";

async function ready(page: Page) {
  await page.goto("/");
  await expect(page.getByText("Type a command and press Enter")).toBeVisible();
  return page.getByLabel("Command input");
}

async function run(page: Page, command: string) {
  const input = page.getByLabel("Command input");
  await input.fill(command);
  await input.press("Enter");
}

test.beforeEach(async ({ page }) => {
  await page.addInitScript(() => {
    if (!sessionStorage.getItem("keep-storage")) localStorage.clear();
  });
});

test("Shift+Enter adds a line and Enter runs the whole input", async ({ page }) => {
  const input = await ready(page);
  await input.fill("a = 1");
  await input.press("Shift+Enter");
  await input.pressSequentially("b = 2");
  await expect(input).toHaveValue("a = 1\nb = 2");
  await input.press("Enter");
  await expect(input).toHaveValue("");
  await expect(page.getByTestId("variable-a")).toBeVisible();
  await expect(page.getByTestId("variable-b")).toBeVisible();
});

test("errors are red, warnings amber, and the workspace is unchanged after an error", async ({ page }) => {
  await ready(page);
  await run(page, "A = [1 2; 3 4];");
  await run(page, "A = A * [1 2 3]");
  const error = page.locator(".line-error");
  await expect(error).toHaveText(
    "Error: Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).",
  );
  await expect(page.getByTestId("variable-A").locator(".value-cell")).toHaveText("[1 2; 3 4]");
  await run(page, "inv([1 2; 2 4])");
  await expect(page.locator(".line-warning")).toHaveText("Warning: Matrix is singular to working precision.");

  const color = (selector: string) => page.locator(selector).first().evaluate((el) => getComputedStyle(el).color);
  expect(await color(".line-error")).not.toBe(await color(".line-output"));
  expect(await color(".line-warning")).not.toBe(await color(".line-output"));
});

test("Up and Down arrows step through history", async ({ page }) => {
  const input = await ready(page);
  await run(page, "x = 1");
  await run(page, "y = 2");
  await input.fill("draft");
  await input.press("ArrowUp");
  await expect(input).toHaveValue("y = 2");
  await input.press("ArrowUp");
  await expect(input).toHaveValue("x = 1");
  await input.press("ArrowDown");
  await input.press("ArrowDown");
  await expect(input).toHaveValue("draft");
});

test("clc clears the transcript only; clear clears the variables", async ({ page }) => {
  await ready(page);
  await run(page, "k = 5");
  await run(page, "clc");
  await expect(page.getByRole("log")).not.toContainText("k =");
  await expect(page.getByTestId("variable-k")).toBeVisible();
  await run(page, "clear");
  await expect(page.getByTestId("variable-k")).toHaveCount(0);
});

test("history: click copies, double click runs, and it survives a reload", async ({ page }) => {
  const input = await ready(page);
  await run(page, "h = 41 + 1");
  await run(page, "clear");
  const item = page.locator(".history-item", { hasText: "h = 41 + 1" });
  await item.click();
  await expect(input).toHaveValue("h = 41 + 1");
  await input.fill("");
  await item.dblclick();
  await expect(page.getByTestId("variable-h")).toBeVisible();

  await page.evaluate(() => sessionStorage.setItem("keep-storage", "1"));
  await page.reload();
  await expect(page.getByText("Type a command and press Enter")).toBeVisible();
  await expect(page.locator(".history-item", { hasText: "h = 41 + 1" }).first()).toBeVisible();
});

test("workspace: name inserts into the input, row opens the matrix view", async ({ page }) => {
  const input = await ready(page);
  await run(page, "M = [1 2.5; -3 4]");
  await input.fill("2 * ");
  await page.getByRole("button", { name: "M", exact: true }).click();
  await expect(input).toHaveValue("2 * M");

  await page.getByTestId("variable-M").locator(".size-cell").click();
  const view = page.locator(".matrix-view");
  await expect(view).toBeVisible();
  await expect(view.locator("td")).toHaveText(["1", "2.5000", "-3", "4"]);
  await expect(view.locator("tbody th")).toHaveText(["1", "2"]);
  await view.getByRole("button", { name: "Close M" }).click();
  await expect(view).toHaveCount(0);

  await run(page, "big = zeros(20, 20);");
  await page.getByTestId("variable-big").press("Enter");
  await expect(page.locator(".matrix-view")).toContainText("too large to show");
});

test("plot opens the plot panel, which can be closed", async ({ page }) => {
  await ready(page);
  await run(page, "x = 0:0.5:3; plot(x, x .^ 2)");
  const panel = page.locator(".plot-panel");
  await expect(panel).toContainText("7 points");
  await expect(panel.locator(".main-svg").first()).toBeVisible();
  await panel.getByRole("button", { name: "Close plot" }).click();
  await expect(panel).toHaveCount(0);
});

test("every example runs from the menu with the keyboard", async ({ page }) => {
  await ready(page);
  const button = page.getByRole("button", { name: /Examples/ });
  const titles = ["Matrix basics", "Solve a linear system", "Rotate points in 2D", "Plot a sine wave", "Dimension error"];
  for (const title of titles) {
    await button.focus();
    await page.keyboard.press("Enter");
    const item = page.getByRole("menuitem", { name: new RegExp(title) });
    await item.focus();
    await page.keyboard.press("Enter");
    await expect(page.getByRole("log")).toContainText(`Running example: ${title}`);
  }
  const log = page.getByRole("log");
  await expect(log).toContainText("x =\n     1\n    -2\n     4");
  await expect(log).toContainText("R =\n    0.7071   -0.7071\n    0.7071    0.7071");
  await expect(page.locator(".line-error").last()).toContainText("Inner dimensions must agree (2x2 * 1x3).");
  await expect(page.locator(".plot-panel")).toContainText("200 points");
});

test("Escape closes the examples menu", async ({ page }) => {
  await ready(page);
  await page.getByRole("button", { name: /Examples/ }).click();
  await expect(page.getByRole("menu")).toBeVisible();
  await page.keyboard.press("Escape");
  await expect(page.getByRole("menu")).toHaveCount(0);
});

test("Clear workspace button empties the variable table", async ({ page }) => {
  await ready(page);
  await run(page, "a = 1; b = 2;");
  await page.getByRole("button", { name: "Clear workspace" }).click();
  await expect(page.getByText("No variables yet.")).toBeVisible();
});

test("theme follows the system setting and can be toggled", async ({ page }) => {
  await page.emulateMedia({ colorScheme: "dark" });
  await ready(page);
  const background = () => page.evaluate(() => getComputedStyle(document.body).backgroundColor);
  const dark = await background();
  await page.getByRole("button", { name: "Switch to light theme" }).click();
  const light = await background();
  expect(light).not.toBe(dark);
  await expect(page.getByRole("button", { name: "Switch to dark theme" })).toBeVisible();
});

test("narrow screens show the side panels as tabs above the command window", async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 800 });
  await ready(page);
  await run(page, "A = [1 2; 3 4]");
  await expect(page.locator(".workspace-panel")).toHaveCount(0);
  await page.getByRole("button", { name: "Workspace (1)" }).click();
  await expect(page.getByTestId("variable-A")).toBeVisible();
  await page.getByRole("button", { name: "History" }).click();
  await expect(page.locator(".history-item")).toHaveText(["A = [1 2; 3 4]"]);
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth);
  expect(overflow).toBe(false);
});
