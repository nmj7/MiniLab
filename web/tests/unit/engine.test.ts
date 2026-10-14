import { afterEach, describe, expect, it, vi } from "vitest";
import { createEngine, loadEngine, resetEngineForTests } from "../../src/engine";
import type { MiniLabModule, RawSession } from "../../src/engine/minilab";

function fakeSession(overrides: Partial<RawSession> = {}): RawSession {
  return {
    evaluate: () => '{"ok":true,"outputs":[],"warnings":[],"error":null,"plot":null}',
    variables: () => "[]",
    clear: () => {},
    delete: () => {},
    ...overrides,
  };
}

function fakeModule(session: RawSession = fakeSession()): MiniLabModule {
  return { MiniLabSession: class { constructor() { return session; } } as unknown as new () => RawSession };
}

afterEach(() => resetEngineForTests());

describe("createEngine", () => {
  it("parses evaluate JSON into an EvalResult", () => {
    const engine = createEngine(
      fakeSession({
        evaluate: (source) =>
          JSON.stringify({
            ok: false,
            outputs: [{ kind: "value", name: "a", text: `a =\n     1` }],
            warnings: ["Warning: w"],
            error: `Error: from ${source}`,
            plot: { x: [1, 2], y: [3, null] },
          }),
      }),
    );
    const result = engine.evaluate("a = 1");
    expect(result.ok).toBe(false);
    expect(result.outputs[0]).toEqual({ kind: "value", name: "a", text: "a =\n     1" });
    expect(result.warnings).toEqual(["Warning: w"]);
    expect(result.error).toBe("Error: from a = 1");
    expect(result.plot).toEqual({ x: [1, 2], y: [3, null] });
  });

  it("parses variables JSON, including non-finite cells", () => {
    const engine = createEngine(
      fakeSession({
        variables: () => '[{"name":"v","rows":1,"cols":2,"preview":"[1 Inf]","data":[[1,"Inf"]]}]',
      }),
    );
    expect(engine.variables()).toEqual([{ name: "v", rows: 1, cols: 2, preview: "[1 Inf]", data: [[1, "Inf"]] }]);
  });

  it("forwards clear", () => {
    const clear = vi.fn();
    createEngine(fakeSession({ clear })).clear();
    expect(clear).toHaveBeenCalledOnce();
  });
});

describe("loadEngine", () => {
  it("loads the module once and caches the engine", async () => {
    const loader = vi.fn(async () => fakeModule());
    const first = await loadEngine(loader);
    const second = await loadEngine(loader);
    expect(first).toBe(second);
    expect(loader).toHaveBeenCalledOnce();
  });

  it("forgets a failed load so the next call retries", async () => {
    const failing = vi.fn(async (): Promise<MiniLabModule> => {
      throw new Error("network down");
    });
    await expect(loadEngine(failing)).rejects.toThrow("network down");
    const working = vi.fn(async () => fakeModule());
    await expect(loadEngine(working)).resolves.toBeDefined();
    expect(working).toHaveBeenCalledOnce();
  });
});

describe("real WebAssembly module", () => {
  it("evaluates the spec example through the typed wrapper", async () => {
    const engine = await loadEngine();
    const result = engine.evaluate("A = [1 2; 3 4]");
    expect(result).toEqual({
      ok: true,
      outputs: [{ kind: "value", name: "A", text: "A =\n     1     2\n     3     4" }],
      warnings: [],
      error: null,
      plot: null,
    });
    expect(engine.variables()).toEqual([
      { name: "A", rows: 2, cols: 2, preview: "[1 2; 3 4]", data: [[1, 2], [3, 4]] },
    ]);
    const failed = engine.evaluate("A * [1 2 3]");
    expect(failed.ok).toBe(false);
    expect(failed.error).toContain("Inner dimensions must agree (2x2 * 1x3).");
    engine.clear();
    expect(engine.variables()).toEqual([]);
  });
});
