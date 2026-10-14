// Types for the Emscripten-generated module (minilab.js), which is built from
// wasm/bindings.cpp by `npm run build:wasm` and is not checked in.

/** One C++ MiniLabSession. Every method returns JSON text; call delete() to free it. */
export interface RawSession {
  evaluate(source: string): string;
  variables(): string;
  clear(): void;
  delete(): void;
}

export interface MiniLabModule {
  MiniLabSession: new () => RawSession;
}

declare const createMiniLab: (options?: Record<string, unknown>) => Promise<MiniLabModule>;
export default createMiniLab;
