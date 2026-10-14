// Command history: the list kept for the History panel and localStorage, and
// the terminal-style cursor used by the Up and Down arrows in the command
// window. Pure functions, so they are unit-tested without a browser.

export const HISTORY_STORAGE_KEY = "minilab.history";
export const MAX_HISTORY = 500;

/** Adds a command at the end (newest at the bottom), dropping the oldest past the limit. */
export function addToHistory(history: readonly string[], command: string): string[] {
  const trimmed = command.trim();
  if (trimmed === "") return [...history];
  const next = [...history, trimmed];
  return next.length > MAX_HISTORY ? next.slice(next.length - MAX_HISTORY) : next;
}

/** The minimal Storage surface used here, so tests can pass a fake. */
export interface StorageLike {
  getItem(key: string): string | null;
  setItem(key: string, value: string): void;
}

/** Reads saved history. Any storage or parse failure gives an empty list. */
export function loadHistory(storage: StorageLike | undefined): string[] {
  try {
    const raw = storage?.getItem(HISTORY_STORAGE_KEY);
    if (!raw) return [];
    const parsed: unknown = JSON.parse(raw);
    if (!Array.isArray(parsed)) return [];
    return parsed.filter((item): item is string => typeof item === "string").slice(-MAX_HISTORY);
  } catch {
    return [];
  }
}

/** Saves history; storage may be unavailable (private mode, blocked), which is ignored. */
export function saveHistory(storage: StorageLike | undefined, history: readonly string[]): void {
  try {
    storage?.setItem(HISTORY_STORAGE_KEY, JSON.stringify(history));
  } catch {
    // History is a convenience; the session works without it.
  }
}

/**
 * Where the Up/Down arrows are in the history. `index` is null while editing a
 * new command; `draft` keeps that unsent text so stepping past the newest
 * entry restores it, as in a terminal.
 */
export interface HistoryCursor {
  index: number | null;
  draft: string;
}

export const initialCursor: HistoryCursor = { index: null, draft: "" };

export interface CursorStep {
  cursor: HistoryCursor;
  /** The text to put in the input line. */
  value: string;
}

/** Up arrow: moves to the previous (older) command. */
export function stepBack(history: readonly string[], cursor: HistoryCursor, current: string): CursorStep {
  if (history.length === 0) return { cursor, value: current };
  if (cursor.index === null) {
    const index = history.length - 1;
    return { cursor: { index, draft: current }, value: history[index] };
  }
  const index = Math.max(0, cursor.index - 1);
  return { cursor: { ...cursor, index }, value: history[index] };
}

/** Down arrow: moves to the next (newer) command, then back to the draft. */
export function stepForward(history: readonly string[], cursor: HistoryCursor, current: string): CursorStep {
  if (cursor.index === null) return { cursor, value: current };
  const index = cursor.index + 1;
  if (index >= history.length) return { cursor: initialCursor, value: cursor.draft };
  return { cursor: { ...cursor, index }, value: history[index] };
}
