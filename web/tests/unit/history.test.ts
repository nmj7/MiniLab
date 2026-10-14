import { describe, expect, it } from "vitest";
import {
  HISTORY_STORAGE_KEY,
  MAX_HISTORY,
  addToHistory,
  initialCursor,
  loadHistory,
  saveHistory,
  stepBack,
  stepForward,
  type StorageLike,
} from "../../src/history/history";

function memoryStorage(initial: Record<string, string> = {}): StorageLike & { data: Record<string, string> } {
  const data = { ...initial };
  return {
    data,
    getItem: (key) => (key in data ? data[key] : null),
    setItem: (key, value) => {
      data[key] = value;
    },
  };
}

const throwingStorage: StorageLike = {
  getItem: () => {
    throw new Error("blocked");
  },
  setItem: () => {
    throw new Error("quota");
  },
};

describe("addToHistory", () => {
  it("appends trimmed commands with the newest last", () => {
    expect(addToHistory(["a = 1"], "  b = 2 ")).toEqual(["a = 1", "b = 2"]);
  });

  it("keeps repeated commands, since every command run is recorded", () => {
    expect(addToHistory(["x"], "x")).toEqual(["x", "x"]);
  });

  it("ignores blank input", () => {
    expect(addToHistory(["x"], "   ")).toEqual(["x"]);
  });

  it("drops the oldest entries past the limit", () => {
    const full = Array.from({ length: MAX_HISTORY }, (_, i) => `c${i}`);
    const next = addToHistory(full, "new");
    expect(next).toHaveLength(MAX_HISTORY);
    expect(next[0]).toBe("c1");
    expect(next[next.length - 1]).toBe("new");
  });

  it("does not modify its input", () => {
    const original = ["a"];
    addToHistory(original, "b");
    expect(original).toEqual(["a"]);
  });
});

describe("loadHistory and saveHistory", () => {
  it("round-trips through storage", () => {
    const storage = memoryStorage();
    saveHistory(storage, ["a = 1", "b"]);
    expect(storage.data[HISTORY_STORAGE_KEY]).toBe('["a = 1","b"]');
    expect(loadHistory(storage)).toEqual(["a = 1", "b"]);
  });

  it("returns an empty list when nothing is saved or storage is missing", () => {
    expect(loadHistory(memoryStorage())).toEqual([]);
    expect(loadHistory(undefined)).toEqual([]);
  });

  it("survives corrupt data", () => {
    expect(loadHistory(memoryStorage({ [HISTORY_STORAGE_KEY]: "{not json" }))).toEqual([]);
    expect(loadHistory(memoryStorage({ [HISTORY_STORAGE_KEY]: '{"a":1}' }))).toEqual([]);
    expect(loadHistory(memoryStorage({ [HISTORY_STORAGE_KEY]: '["ok", 3, null]' }))).toEqual(["ok"]);
  });

  it("swallows storage errors", () => {
    expect(loadHistory(throwingStorage)).toEqual([]);
    expect(() => saveHistory(throwingStorage, ["a"])).not.toThrow();
  });
});

describe("arrow-key cursor", () => {
  const history = ["first", "second", "third"];

  it("Up walks from newest to oldest and stops at the oldest", () => {
    let step = stepBack(history, initialCursor, "draft");
    expect(step.value).toBe("third");
    step = stepBack(history, step.cursor, step.value);
    expect(step.value).toBe("second");
    step = stepBack(history, step.cursor, step.value);
    expect(step.value).toBe("first");
    step = stepBack(history, step.cursor, step.value);
    expect(step.value).toBe("first");
  });

  it("Down walks forward and then restores the unsent draft", () => {
    let step = stepBack(history, initialCursor, "half typed");
    step = stepBack(history, step.cursor, step.value);
    expect(step.value).toBe("second");
    step = stepForward(history, step.cursor, step.value);
    expect(step.value).toBe("third");
    step = stepForward(history, step.cursor, step.value);
    expect(step.value).toBe("half typed");
    expect(step.cursor).toEqual(initialCursor);
  });

  it("does nothing without history or when already editing a new command", () => {
    expect(stepBack([], initialCursor, "x")).toEqual({ cursor: initialCursor, value: "x" });
    expect(stepForward(history, initialCursor, "x")).toEqual({ cursor: initialCursor, value: "x" });
  });
});
