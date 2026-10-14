// Runs every golden case in tests/golden through the WebAssembly build and
// compares the output with the expected .out file, using the same rules as
// the native runner (tests/test_golden.cpp): each line of the .m file is a
// separate command, and each result prints its warnings, outputs and error.
// This shows the browser build prints exactly what the native CLI prints.
//
//   node wasm/golden_test.mjs
import { readdirSync, readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import createMiniLab from "../web/src/engine/minilab.js";

const goldenDir = join(dirname(fileURLToPath(import.meta.url)), "..", "tests", "golden");
const module = await createMiniLab();

function formatResult(result) {
    let out = "";
    for (const warning of result.warnings) out += warning + "\n";
    for (const output of result.outputs) out += output.text + "\n";
    if (result.error !== null) out += result.error + "\n";
    return out;
}

const cases = readdirSync(goldenDir).filter((f) => f.endsWith(".m")).sort();
let failures = 0;
for (const file of cases) {
    const name = file.slice(0, -2);
    const session = new module.MiniLabSession();
    try {
        let actual = "";
        for (const line of readFileSync(join(goldenDir, file), "utf8").split("\n")) {
            actual += formatResult(JSON.parse(session.evaluate(line)));
        }
        const expected = readFileSync(join(goldenDir, name + ".out"), "utf8");
        if (actual === expected) {
            console.log(`ok   ${name}`);
        } else {
            failures++;
            console.log(`FAIL ${name}\n--- expected ---\n${expected}--- actual ---\n${actual}`);
        }
    } finally {
        session.delete();
    }
}

console.log(`${cases.length - failures} of ${cases.length} golden cases passed in WebAssembly.`);
process.exit(failures === 0 ? 0 : 1);
