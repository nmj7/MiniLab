// TypeScript shapes of the JSON returned by the C++ MiniLabSession
// (see wasm/MiniLabSession.hpp).

export interface OutputEntry {
  /** "value" for a displayed variable, "text" for output printed by a built-in such as who. */
  kind: "value" | "text";
  /** The variable shown ("ans" for unnamed results); empty for text. */
  name: string;
  text: string;
}

export interface PlotData {
  /** Non-finite points arrive as null, which Plotly draws as a gap. */
  x: (number | null)[];
  y: (number | null)[];
}

export interface EvalResult {
  ok: boolean;
  outputs: OutputEntry[];
  /** Full display text, e.g. "Warning: Matrix is singular to working precision." */
  warnings: string[];
  /** Full display text, e.g. "Error: Unrecognized function or variable 'x'." */
  error: string | null;
  plot: PlotData | null;
}

/** A matrix element; JSON cannot hold Inf or NaN, so those arrive as strings. */
export type MatrixCell = number | "Inf" | "-Inf" | "NaN";

export interface VariableInfo {
  name: string;
  rows: number;
  cols: number;
  /** Short value summary, e.g. "[1 2; 3 4]" or "10x10 double". */
  preview: string;
  /** Row-major values, present only for matrices of at most 100 elements. */
  data?: MatrixCell[][];
}

/** The typed interface every component uses to talk to the interpreter. */
export interface Engine {
  evaluate(source: string): EvalResult;
  variables(): VariableInfo[];
  clear(): void;
}
