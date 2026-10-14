// Loads the MiniLab WebAssembly module once and wraps its JSON API in typed
// methods. Components call loadEngine() and use the returned Engine; nothing
// else touches the raw module.
import type { MiniLabModule, RawSession } from "./minilab";
import type { Engine, EvalResult, VariableInfo } from "./types";

export type { Engine, EvalResult, MatrixCell, OutputEntry, PlotData, VariableInfo } from "./types";

/** Wraps one raw session. Exported separately so it can be tested with a fake session. */
export function createEngine(session: RawSession): Engine {
  return {
    evaluate: (source) => JSON.parse(session.evaluate(source)) as EvalResult,
    variables: () => JSON.parse(session.variables()) as VariableInfo[],
    clear: () => session.clear(),
  };
}

type ModuleLoader = () => Promise<MiniLabModule>;

const defaultLoader: ModuleLoader = async () => {
  const { default: createMiniLab } = await import("./minilab.js");
  return createMiniLab();
};

let cached: Promise<Engine> | null = null;

/**
 * Loads the module and creates the page's single session. Repeated calls share
 * one load; a failed load is forgotten so the next call can retry.
 */
export function loadEngine(loader: ModuleLoader = defaultLoader): Promise<Engine> {
  if (!cached) {
    cached = loader()
      .then((module) => createEngine(new module.MiniLabSession()))
      .catch((error: unknown) => {
        cached = null;
        throw error;
      });
  }
  return cached;
}

/** Forgets the cached engine. For tests only. */
export function resetEngineForTests(): void {
  cached = null;
}
