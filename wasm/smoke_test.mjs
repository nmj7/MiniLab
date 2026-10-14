// Plain Node check that the WebAssembly build works end to end: load the
// module, evaluate `A = [1 2; 3 4]`, and verify the JSON from evaluate() and
// variables(). Run after building the module:
//
//   node wasm/smoke_test.mjs
import assert from "node:assert/strict";
import createMiniLab from "../web/src/engine/minilab.js";

const module = await createMiniLab();
const session = new module.MiniLabSession();

try {
    const result = JSON.parse(session.evaluate("A = [1 2; 3 4]"));
    assert.deepEqual(result, {
        ok: true,
        outputs: [{ kind: "value", name: "A", text: "A =\n     1     2\n     3     4" }],
        warnings: [],
        error: null,
        plot: null,
    });

    const variables = JSON.parse(session.variables());
    assert.deepEqual(variables, [
        { name: "A", rows: 2, cols: 2, preview: "[1 2; 3 4]", data: [[1, 2], [3, 4]] },
    ]);

    // Errors come back as data, never as JavaScript exceptions.
    const failed = JSON.parse(session.evaluate("A * [1 2 3]"));
    assert.equal(failed.ok, false);
    assert.equal(
        failed.error,
        "Error: Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).",
    );

    session.clear();
    assert.deepEqual(JSON.parse(session.variables()), []);

    console.log("evaluate:", JSON.stringify(result));
    console.log("variables:", JSON.stringify(variables));
    console.log("WASM smoke test passed.");
} finally {
    session.delete();
}
