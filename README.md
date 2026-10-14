# MiniLab

A small MATLAB-style matrix language: a C++17 interpreter compiled to WebAssembly, running in a browser workspace with a command window, variable panel, history and plots.

<!-- After pushing to GitHub, replace OWNER/REPO in the badge and demo link below. -->
[![CI](https://github.com/OWNER/REPO/actions/workflows/ci.yml/badge.svg)](https://github.com/OWNER/REPO/actions/workflows/ci.yml)
**Live demo:** https://OWNER.github.io/REPO/ (deployed by CI from `main`; see [Deploying](#deploying))

![Running the Examples menu: matrix basics, solving a linear system, a sine-wave plot and a dimension error](docs/demo.gif)

The same C++ core runs as a native command-line REPL and, compiled with Emscripten, inside the browser. There is no server.

## Quick start

**Native CLI** (CMake 3.20+, a C++17 compiler):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/minilab                 # interactive REPL; type exit to leave
./build/minilab < script.m      # run a file and print a transcript
ctest --test-dir build          # unit, golden and CLI tests
```

**Web app** (Emscripten and Node; CI uses Node 22, development used Node 24):

```sh
cd web
npm ci
npm run build:wasm      # emcmake builds web/src/engine/minilab.{js,wasm}
npm run dev             # http://localhost:5173
npm test                # Vitest
npm run test:e2e        # Playwright (run `npx playwright install chromium` once)
npm run build           # static site in web/dist
```

## Language

Every value is a double-precision matrix; a scalar is 1x1. Statements end at a newline, `,` or `;`, and `;` hides the output.

```
>> A = [1 2; 3 4]
A =
     1     2
     3     4
>> x = inv(A) * [5; 6]
x =
   -4.0000
    4.5000
>> A * [1 2 3]
Error: Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).
```

| Feature | Example |
| --- | --- |
| Matrix literals, spaces or commas between elements | `[1 2; 3 4]`, `[1, -2]`, `[A; 5 6]` |
| Arithmetic and matrix product | `A + 1`, `A - B`, `A * B`, `-A` |
| Element-wise operators | `A .* B`, `A ./ 2`, `A .^ 2` |
| Division | `A / 2` (scalar divisor), `A \ b` (solves `A*x = b`) |
| Powers | `2^10`, `A^3` (square matrix, non-negative integer power) |
| Transpose | `A'` |
| Ranges | `1:5`, `0:0.25:1`, `5:-1:1` |
| Indexing (1-based, column-major linear) | `A(2, 1)`, `A(3)`, `A(2, :)`, `A(:, 1)`, `v(2:4)` |
| Index assignment | `A(1, 2) = 9`, `A(2, :) = [7 8]`, `A(:) = 1:4` |
| `ans` | `3 + 4` stores 7 in `ans` |
| Comments | `x = 1  % a comment` |
| Constants | `pi`, `e`, `Inf`, `NaN` |

**Built-in functions** (29):

| Group | Functions |
| --- | --- |
| Construction | `zeros`, `ones`, `eye`, `rand`, `rng` (seed), `linspace` |
| Shape | `size`, `numel`, `length`, `reshape` |
| Linear algebra | `det`, `inv`, `trace`, `rank`, `norm` |
| Reductions (column-wise) | `sum`, `mean`, `max`, `min` |
| Element-wise math | `abs`, `sqrt`, `exp`, `log`, `sin`, `cos`, `round` |
| Plotting and workspace | `plot`, `clear`, `who` |

Errors follow MATLAB's wording where possible, never end the session, and leave the variables exactly as they were before the failing command. A singular matrix gives `Warning: Matrix is singular to working precision.` and Inf values instead of stopping.

## Architecture

```
source text ─► Lexer ─► Parser ─► AST ─► Evaluator ─► Formatter ─► display text
                                             │
                                  Environment, Builtins
```

All of it sits behind one `Interpreter` facade (`evaluate(source) -> Result`). The native CLI calls it directly. The browser calls it through `MiniLabSession`, a thin JSON wrapper exposed with Embind. The core has no UI or browser code.

- **Matrix engine** (`Matrix.hpp`). A `Matrix<T>` template with row-major `std::vector` storage, bounds-checked access, MATLAB-style scalar broadcasting, and named element-wise operations. `determinant`, `inverse`, `solve` and `rank` use Gaussian elimination with partial pivoting; `inverse` and `solve` report a singular matrix instead of dividing by a near-zero pivot. Multiplication uses the cache-friendly i-k-j loop order, with the naive i-j-k version kept for the benchmark.
- **Lexer** (`Lexer.hpp`). Handles MATLAB's two context-sensitive rules. Inside `[ ]` it tracks bracket depth and inserts a comma where whitespace separates elements: `[1 -2]` is two elements, but `[1 - 2]` is one. A `'` is a transpose when the previous token ends a value (a name, number, `)`, `]` or another `'`).
- **Parser** (`Parser.hpp`). Hand-written recursive descent, one method per grammar rule, from ranges down to primaries. `^` is left-associative and shares a level with `'`, so `2^3^2` is 64 and `-2^2` is -4, as in MATLAB. Syntax errors carry a line and column.
- **Evaluator** (`Evaluator.hpp`). Implements the visitor interfaces, so each node type has its own `visit` method. It decides at run time whether `name(args)` is indexing (a variable) or a call (a built-in). Each statement runs inside a copy-on-failure guard that restores the environment if anything throws.
- **Built-ins** (`Builtins.hpp`). A registry of name → {min args, max args, function}. Argument counts are checked once, in the registry; adding a built-in is one registration line plus one function.
- **Formatter** (`Formatter.hpp`). Produces MATLAB "format short" text (integer columns, 4 decimals, exponents, `Inf`/`NaN`, `[]`) so the CLI and the browser print identical output.
- **Browser** (`web/`). React 18 and TypeScript on Vite. `loadEngine()` loads the WebAssembly module once and exposes a typed `Engine`; Plotly loads lazily on the first `plot`.

AST class hierarchy (`Ast.hpp`); children are owned by `std::unique_ptr`:

```
Expr (abstract: accept(ExprVisitor&) -> Value)
├── NumberExpr
├── IdentExpr
├── MatrixExpr            rows of element expressions
├── UnaryExpr             -x, +x
├── BinaryExpr            + - * / \ .* ./ ^ .^
├── RangeExpr             start[:step]:stop
├── PostfixTransposeExpr  x'
├── CallOrIndexExpr       name(args), resolved at run time
└── ColonExpr             bare ':' inside an index

Stmt (abstract: accept(StmtVisitor&), suppressOutput)
├── AssignStmt            x = expr
├── IndexAssignStmt       A(i, j) = expr
└── ExprStmt              expr  (result stored in ans)
```

## Testing

- **GoogleTest unit tests** cover the matrix engine (including every dimension error), lexer, parser (precedence, nested matrices, error positions), formatter, evaluator, indexing, every built-in with wrong argument counts, the exact text of every error in the spec, and the browser JSON API.
- **Golden tests**: each case in `tests/golden/` is a `name.m` input and a `name.out` expected display, run line by line through one session. The expected outputs were written by hand from hand-computed values and MATLAB's documented behavior, not generated by MiniLab. The first lines of each `.m` file record where its values come from.
- **CLI test**: pipes the spec's example session into the real `minilab` binary and compares the transcript byte for byte.
- **WebAssembly**: a Node script loads the module and checks the JSON for `A = [1 2; 3 4]`, and another runs every golden case through WebAssembly to confirm the browser prints exactly what the CLI prints.
- **Frontend**: Vitest covers the engine wrapper (including the real module) and the history logic; Playwright covers the smoke test and each interface behavior (keys, history, workspace, matrix view, plots, examples, themes, narrow layout).
- **CI** (`.github/workflows/ci.yml`): `native` (build and `ctest`), `sanitizers` (AddressSanitizer and UBSan with `-fno-sanitize-recover=all`), `web` (WebAssembly build, Node checks, Vitest, site build, Playwright), and `deploy` (GitHub Pages, `main` only, after the others pass).

Counts from a local run on 2026-10-14:

| Suite | Result |
| --- | --- |
| GoogleTest (`minilab_tests`) | 226 tests passed, including 27 golden cases |
| CTest (GoogleTest + CLI session) | 227 of 227 passed |
| Same suite under ASan + UBSan | 227 of 227 passed, no sanitizer reports |
| Golden cases through WebAssembly | 27 of 27 passed |
| Vitest | 18 passed |
| Playwright | 13 passed |

## Benchmark

Naive i-j-k versus cache-friendly i-k-j multiplication of square matrices (`cli/bench.cpp`). Each number is the median of 15 runs (128, 256) or 7 runs (512), and the two products are checked to match before timing.

Machine: Apple M4 (Mac16,12), 24 GB RAM, macOS 15.3, Apple clang 17.0.0, Release build (`-O3`). This is run 2 of the three runs in [docs/benchmark-results.md](docs/benchmark-results.md):

| Size | Naive i-j-k (ms) | Cache-friendly i-k-j (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 128 | 1.09 | 0.20 | 5.3x |
| 256 | 11.13 | 2.06 | 5.4x |
| 512 | 104.47 | 16.52 | 6.3x |

Across the three recorded runs, the 512x512 speedup was 6.2x to 6.4x. The inner loop of the i-k-j order walks rows of both `B` and the result contiguously, which keeps cache lines in use and lets the compiler vectorize it; the i-j-k inner loop strides down a column of `B`. Reproduce with:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release && cmake --build build-release --target minilab_bench
./build-release/minilab_bench
```

## Design decisions

Every place where the spec was ambiguous, and the behavior chosen (MATLAB's, where it applies), is recorded in [DECISIONS.md](DECISIONS.md). Examples:

- `^` is left-associative, as in MATLAB.
- The matrix-multiply error uses the example session's wording.
- `Inf` and `NaN` travel through JSON as strings in workspace data and as `null` in plot data.
- Golden outputs were derived by hand rather than produced by running MATLAB.

## Limitations and next steps

- **Not MATLAB-compatible beyond the subset above.** There are no strings, cell arrays, structs, complex numbers (`sqrt(-1)` is NaN), logical values or comparison operators, and no file I/O.
- **No control flow or functions yet.** `if`, `for`, `while` and user-defined functions are the planned stretch goals.
- **Indexing gaps.** No `end` inside an index, and no growing a matrix by assigning past its edge.
- **No matrix right division.** `A / B` requires a scalar `B`.
- **Display differences from MATLAB:**
  - wide matrices aren't split into "Columns 1 through N" blocks
  - large or tiny decimals in a matrix print each element in exponent form, instead of a shared `1.0e+03 *` scale factor
  - `1x0` results show as `[]`
- **Numerical methods differ from MATLAB's.** `rank` and the 2-norm use elimination and a Jacobi eigenvalue method rather than an SVD. `det` uses elimination, so `det([1 2; 3 4])` is exactly `-2` where MATLAB prints `-2.0000`.
- **`rand` is reproducible but not MATLAB's sequence.** A given `rng` seed always gives the same numbers, but different ones from MATLAB.
- **Planned:** control flow, scripts and functions, matrix right division, and an `lu(A)` built-in shared by `det`, `inv` and `\`.

## Deploying

The `deploy` job publishes `web/dist` to GitHub Pages on every push to `main`, after `native`, `sanitizers` and `web` pass. To turn it on:

1. Push the repository to GitHub.
2. In **Settings → Pages**, set **Source** to **GitHub Actions**.
3. Replace `OWNER/REPO` at the top of this README with your repository.

The Pages site needs a public repository on GitHub's free plan; private repositories need a paid plan for Pages.
