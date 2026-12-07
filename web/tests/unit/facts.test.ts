import { describe, expect, it } from "vitest";
import { FACTS, factAt } from "../../src/facts";

describe("corgi facts", () => {
  it("has facts about both C++ and MATLAB", () => {
    expect(FACTS.some((f) => f.topic === "C++")).toBe(true);
    expect(FACTS.some((f) => f.topic === "MATLAB")).toBe(true);
  });

  it("keeps every fact short enough for the speech bubble", () => {
    for (const fact of FACTS) {
      expect(fact.text.length).toBeGreaterThan(0);
      expect(fact.text.length).toBeLessThanOrEqual(140);
    }
  });

  it("wraps around the list in both directions", () => {
    expect(factAt(0)).toBe(FACTS[0]);
    expect(factAt(FACTS.length)).toBe(FACTS[0]);
    expect(factAt(FACTS.length + 2)).toBe(FACTS[2]);
    expect(factAt(-1)).toBe(FACTS[FACTS.length - 1]);
  });
});
