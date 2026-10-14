# Design decisions

Places where the spec was ambiguous, the choice made, and why. Per the spec's
working rules, the default is MATLAB's behavior.

## Milestone 1: matrix engine

- **Matrix-multiply error text.** The spec gives two wordings: the example session
  shows `Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).`
  and the errors table shows `Inner dimensions must agree (2x2 * 1x3).` The engine uses
  the example-session wording, because Milestone 3 requires that session to match line for line.
  The `Error: ` prefix is added by the display layer, not stored in the exception.
- **1x1 operands broadcast in the engine.** `+`, `-`, `*` and the element-wise ops treat
  a 1x1 matrix as a scalar, as MATLAB does, so the evaluator does not special-case scalars.
  The empty 0x0 matrix is not a scalar, so `zeros(2) + []` is a dimension error (as in MATLAB).
- **0-based C++ access, 1-based messages.** `Matrix::operator()(i, j)` takes 0-based indices,
  but its `IndexError` message reports 1-based positions (`Index (3,1) exceeds matrix dimensions (2x2).`),
  so the interpreter can show it unchanged.
- **Singular matrices throw `SingularMatrixError`.** `inverse()` and `solve()` throw instead of
  dividing by a zero pivot. The evaluator (Milestone 4) will catch it, emit
  `Warning: Matrix is singular to working precision.`, and return Inf values, as the spec requires.
- **Singularity and rank tolerance.** A pivot counts as zero when
  `|pivot| <= max(m, n) * eps * max|A(i,j)|`. MATLAB's `rank` uses the same form with the
  2-norm instead of the largest entry, and `inv` warns based on `rcond`; this simpler
  threshold agrees on exactly singular and well-conditioned inputs.
- **`det` uses an exact-zero pivot check,** so `det([1 2; 2 4])` is exactly 0 and nearly
  singular matrices return tiny non-zero values, as MATLAB's LU-based `det` does. `det([])` is 1.
- **Other shape messages.** MATLAB's `inv`/`det` say `Matrix must be square.`; the engine adds the
  shape: `Matrix must be square (2x3).` For `A\b` with mismatched rows it uses
  `Matrix dimensions must agree (2x2 \ 3x1).`
- **Floating-point only linear algebra.** `determinant`, `inverse`, `solve` and `rank` are
  guarded by a `static_assert` for floating-point `T`, since elimination with integer
  division gives wrong answers. `Matrix<int>` tests cover arithmetic and transpose.
- **`.^` with a negative base and fractional exponent** returns NaN (C++ `std::pow`), where
  MATLAB returns a complex number. Complex numbers are out of scope.

## Milestone 2: lexer and parser

- **`^` is left-associative, not right.** The spec's grammar rule `power := postfix [ '^' unary ]`
  makes `2^3^2` mean `2^(3^2) = 512`, but the spec's own test says it is 64, which is MATLAB's
  left-to-right behavior. The parser uses `power := postfix { ('^' | '.^') exponent | "'" }`.
  This also gives `^` and `'` the same precedence, evaluated left to right as in MATLAB, so
  `A^2'` is `(A^2)'`.
- **A sign after `^` binds to the next operand only** (`exponent := ('-'|'+') exponent | callOrPrimary`),
  so `2^-1` is 0.5 and `-2^-2` is -0.25, as in MATLAB. `-2^2` stays `-(2^2) = -4`.
- **Only a name can take an argument list.** `f(1)(2)`, `(A)(1)` and `A'(1)` are syntax errors
  (`Unexpected '('`), matching MATLAB, which rejects chained indexing on a result.
- **Index assignment is found by look-ahead.** A statement that reads `IDENT ( ... ) =` is an
  `IndexAssignStmt`. The grammar in the spec only lists `IDENT '=' expression`; the extra form
  is needed for `A(i, j) = value` from the indexing section.
- **Rows require commas in the parser** (`row := expression { ',' expression }`). The spec shows the
  comma as optional, but the lexer already inserts implicit commas wherever whitespace separates
  elements, so the parser never needs to guess.
- **Matrix literals accept extra separators** as MATLAB does: leading or trailing newlines,
  `[1 2;]`, `[1, 2,]` and `[;]` (empty).
- **Whitespace rules inside `[ ]`.** A space before `(` starts a new element (`[a (1)]` is two
  elements, `[a(1)]` is indexing). A `+`/`-` with a space before it and none after starts a new
  element (`[1 -2]`, `[a +b]`). Inside parentheses within brackets, whitespace is ignored.
- **Number lexing.** `1.*2` lexes as `1 .* 2` (the dot belongs to the operator). `2e` is the number 2
  followed by the name `e`, since an exponent needs digits.
- **Syntax error wording.** Besides the spec's `Unexpected ']' at line 1, column 8.`, the parser
  says `Unexpected end of input at ...` and `Unexpected end of line at ...`. The lexer says
  `Invalid character '$' at ...` and, for a quote that is not a transpose,
  `Strings are not supported at line L, column C.`
- **`Value` exists early.** The AST's `accept` returns a `Value` as the spec requires, so a minimal
  `Value` (a wrapper around `Matrix<double>`) was added now; Milestone 3 fills it out.
- **A `StmtVisitor` for statements.** The spec names a visitor only for expressions. Statements use
  the same pattern, with `void` results, so the evaluator dispatches on statement type the same way.

## Milestone 3: evaluator and CLI

- **`inv` is registered early.** The example session that Milestone 3 must reproduce calls
  `inv(A)`, but built-ins are Milestone 4. The `BuiltinRegistry` (with argument-count checks) was
  added in Milestone 3 with only `inv`; Milestone 4 completed the set.
- **Indexing was stubbed in Milestone 3** and implemented in Milestone 4.
- **Compact display.** Output follows the spec's session: `name =` on one line, the values on the
  next, no blank lines (MATLAB's `format compact`). Scalars use the same layout (`x =\n     5`).
- **Column widths (MATLAB `format short`).** Integer matrices use 6-character columns while every
  value is below 1000, and 12-character columns beyond; non-integers use `%.4f` in 10-character
  columns. Columns widen to keep at least a two-space gap. An exact zero in a decimal matrix
  prints as `0`, and `-0` prints as `0`, as in MATLAB.
- **Exponent notation instead of a scale factor.** MATLAB prints matrices with large or tiny
  non-integers as `1.0e+03 *` followed by scaled values. MiniLab prints each element in `%.4e`
  instead (used for non-integers at or above 1000 or below 0.001, and integers at or above 1e9).
  Scalars match MATLAB; matrices in this range do not.
- **No column wrapping.** Wide matrices print on one line per row; MATLAB splits them into
  "Columns 1 through 8" blocks at the terminal width.
- **All empty matrices display as `[]`**, including `1x0` results such as `1:0`, which MATLAB shows
  as `1×0 empty double row vector`.
- **A bare variable name** (`x`) displays as `x = ...` and does not change `ans`, as in MATLAB.
- **Error and warning text in `Result` includes the prefix** (`Error: ...`, `Warning: ...`) so the
  CLI and the browser print the formatter's text unchanged. A statement's warnings print before
  its output, as MATLAB does.
- **Multi-statement input stops at the first error**; earlier statements keep their effects and
  output, as when MATLAB runs a script. A syntax error anywhere in the input runs nothing.
- **Failure guard.** `Evaluator::execute` snapshots the environment before each statement and
  restores it if the statement throws, as the spec asks.
- **Messages without a spec wording:**
  - `Right division requires a scalar divisor (2x2 / 2x2).` (matrix `/` is a stretch goal)
  - `Incorrect dimensions for raising a matrix to a power (2x3 ^ 1x1). Use .^ for element-wise power.`
  - `Matrix power requires a non-negative integer exponent.`
  - `Range operands must be scalars (got 1x2).` MATLAB instead uses the first element with a
    warning; the spec says range operands are scalars.
  - `Not enough input arguments for 'inv'.` (the counterpart of the spec's "Too many" message)
- **Singular `A\b`** warns and returns an Inf matrix of the result's shape, like `inv`.
- **Ranges** compute the element count with a small tolerance and build values from both ends,
  so `0:0.1:1` has 11 elements and ends exactly at 1, as in MATLAB.
- **CLI.** When stdin is not a terminal, each command is echoed after `>> `, so
  `minilab < session.m` prints a transcript; the `cli_spec_session` test compares that transcript
  with the spec's session byte for byte. The CLI reads one line per command (no multi-line
  brackets yet) and stops on `exit`, `quit` or end of input. Errors print to stdout so the
  transcript stays in order.

## Milestone 4: indexing, built-ins and errors

- **Indexing beyond the spec's minimum.** Besides `A(i, j)`, `A(i)` and `:`, indices may be vectors
  or ranges (`A([1 2], 2)`, `v(2:4)`), as in MATLAB. A linear index into a vector keeps the vector's
  orientation; otherwise the result takes the index's shape; `A(:)` is a column. `A()` returns `A`.
- **No `end` inside indices.** `A(end)` is not in the spec and is not supported (`end` is an
  ordinary, undefined name).
- **No growth by assignment** (a stretch goal). Assigning outside the matrix raises the same
  `Index (r,c) exceeds matrix dimensions (RxC).` error as reading, and assigning into an undefined
  variable raises `Unrecognized function or variable 'B'.` (MATLAB would create or grow it).
- **Assignment size rule.** The right side must be a scalar or have as many elements as the
  selection; values are written in column-major order. Mismatch message:
  `Unable to perform assignment because the left side is 1x2 and the right side is 1x3.`
- **Other index messages.** A linear index past the end says `Index (5) exceeds matrix dimensions (2x2).`
  (same shape as the spec's 2-D message). A zero, negative or fractional index says
  `Index in position 1 is invalid. Array indices must be positive integers.` (MATLAB adds
  "or logical values"; there are no logicals here). More than two indices are rejected.
- **Built-ins that return nothing.** `clear`, `who`, `plot` and `rng` return no value. As a statement
  they leave `ans` alone; used inside an expression they raise
  `Too many output arguments for 'clear'.`
- **`rand` seed option is `rng(seed)`**, MATLAB's mechanism. Every session starts from seed 0, so
  `rand` is reproducible by default. The generator is `std::mt19937_64` with 53-bit doubles in
  (0, 1), filled in column-major order. Values are deterministic across platforms but do not
  match MATLAB's numbers.
- **Accepted argument forms.** `zeros`, `ones`, `eye` and `rand` accept `()`, `(n)`, `(m, n)` and
  `([m n])`; negative sizes mean 0 and fractional sizes are an error (`Size inputs must be integers.`).
  `sum` and `mean` accept a dimension argument (1 or 2). `max`/`min` accept a second matrix for an
  element-wise result and ignore NaN. `size(A, dim)` is supported. `linspace` defaults to 100 points.
  `reshape` accepts `(A, m, n)` or `(A, [m n])` and keeps column-major order.
- **`norm`.** `norm(v)` is the Euclidean length and `norm(v, p)` supports p >= 1 and +/-Inf. For a
  matrix, `norm(A)` is the 2-norm, computed as the square root of the largest eigenvalue of `A'*A`
  with the Jacobi method (no SVD); `norm(A, 1)` and `norm(A, Inf)` are also supported.
- **Empty reductions follow MATLAB:** `sum([])` is 0, `mean([])` is NaN, `max([])` is `[]`.
- **No complex numbers.** `sqrt(-1)` and `log(-1)` return NaN where MATLAB returns complex values.
- **Constants.** `pi`, `e`, `Inf`, `NaN`, plus lowercase `inf` and `nan` as in MATLAB. `e` is not a
  MATLAB constant but the spec lists it. Variables shadow constants and functions.
- **`who` output** is `Your variables are:` followed by the names on one line, separated by two
  spaces (MATLAB pads names into columns). Built-in text is returned as an output entry with
  kind `"text"`.
- **The CLI prints a notice for plots:** `Plot created with N points. Plots are shown in the web workspace.`
- **`clear` takes no arguments.** MATLAB's `clear x` uses command syntax with a string argument;
  neither is supported, so `clear` always removes every variable.
- **Golden test format.** Each line of a `.m` file runs as its own command in one session, like
  typing it into the CLI, so a case can show an error and continue. Expected outputs were written
  by hand from hand-computed values and MATLAB's documented behavior; they were not produced by
  running MATLAB. Cases where MiniLab is known to differ from MATLAB's exact digits are left out:
  for example, MATLAB prints `det([1 2; 3 4])` as `-2.0000` (LU round-off), while MiniLab's
  elimination gives exactly `-2`.

## Milestone 5: WebAssembly bridge

- **JSON lives in a plain C++ class.** `wasm/MiniLabSession.{hpp,cpp}` wraps one `Interpreter` and
  produces the JSON strings; it has no Emscripten dependency, so `tests/test_session.cpp` checks
  the exact JSON natively. `wasm/bindings.cpp` only exposes that class with Embind. The core
  library stays free of JSON and browser code.
- **JSON key order** follows the spec (`ok`, `outputs`, `warnings`, `error`, `plot`) by using
  `nlohmann::ordered_json`.
- **Non-finite numbers.** JSON cannot represent Inf or NaN. In `variables()` `data`, they are the
  strings `"Inf"`, `"-Inf"` and `"NaN"`, so the matrix view can show them; in `plot` arrays they
  are `null`, which Plotly draws as a gap.
- **`data` limit lives in the core** as `kVariableDataLimit = 100`: `VariableInfo` carries an
  optional copy of the matrix only for matrices of at most 100 elements, so listing a workspace
  never copies large matrices.
- **Module name.** The ES6 factory is exported as `createMiniLab` (`-sEXPORT_NAME`), imported as
  `import createMiniLab from "./minilab.js"`. Beyond the spec's flags, the build uses `-lembind`
  for Embind. `-fexceptions` is applied to every target in the Emscripten build (core included),
  since Emscripten disables exceptions by default and the interpreter reports errors with them.
- **Generated files are not committed.** `web/src/engine/minilab.js` and `minilab.wasm` are build
  outputs (in `.gitignore`); CI builds them in the `web` job.
- **Emscripten version.** Built and tested locally with Emscripten 6.0.12 (Homebrew); CI pins
  `mymindstorm/setup-emsdk` to the same version.
- **Extra WebAssembly check.** Besides the required Node smoke test (`wasm/smoke_test.mjs`),
  `wasm/golden_test.mjs` runs every golden case through the WebAssembly build, to show the
  browser and the native CLI print identical text. Both run in the CI `web` job.
- **CI `web` job scope.** For now it builds the module and runs the two Node checks. `npm ci`,
  Vitest and `npm run build` are added in Milestone 6, when `web/` exists.

## Milestone 6: frontend

- **Stack versions** (resolved by npm): React 18.3.1, Vite 5.4, TypeScript 5.6, Vitest 2.1,
  Playwright 1.64, react-plotly.js 2.6 with `plotly.js-basic-dist-min` 2.35 through the
  `react-plotly.js/factory` entry, so the bundle carries Plotly's basic (line chart) build
  only. JetBrains Mono is bundled from `@fontsource/jetbrains-mono`, so no external font request.
- **Plotly loads lazily.** `PlotPanel` is a `React.lazy` chunk (~1.1 MB, ~377 kB gzipped) fetched on
  the first `plot`, so the first page load is the app (~160 kB) plus the WebAssembly module
  (~250 kB). The Vite chunk-size warning limit is raised to 1200 kB for that chunk.
- **One session per page.** `loadEngine()` creates a single `MiniLabSession` that lives for the
  page, so `delete()` is never needed; a failed load is not cached, so a retry can succeed.
- **Engine wrapper testability.** `createEngine(rawSession)` is separate from `loadEngine` so
  Vitest can check JSON parsing with a fake session; one more Vitest case loads the real
  WebAssembly module in Node.
- **Examples run line by line.** Each line of an example runs as its own command, exactly as if
  typed, so the transcript and history show every step and comments read as narration. A short
  italic notice ("Running example: ...") marks where each example starts.
- **`clc` is handled by the frontend** and never reaches the engine; it is still recorded in
  history. **`clear`** goes to the engine like any command. The **Clear workspace** button calls
  `engine.clear()` and prints a notice.
- **History records every command**, including repeats, newest at the bottom, capped at 500 and
  saved to `localStorage` under `minilab.history` (reads and writes wrapped in try/catch). A
  Clear button empties it. Up/Down only browse history when the caret is on the first/last line
  of the input, so they still move within a multi-line command; the unsent draft is restored
  after stepping past the newest entry.
- **Workspace interactions.** The variable name is a button that inserts the name at the caret;
  clicking anywhere else on the row (or Enter on the focused row) opens the matrix view. Matrices
  over 100 elements have no `data`, so the matrix view explains how to index into them instead.
  Matrix view cells show integers as-is and other numbers to 4 decimals.
- **Theme.** Follows `prefers-color-scheme` until the user toggles it; the choice is saved in
  `localStorage` (`minilab.theme`) and applied as `data-theme` on `<html>`.
- **Narrow screens (< 900 px).** The history and workspace panels become two toggle tabs above the
  command window ("Workspace (n)" and "History"); the selected panel appears above the command
  window, capped at 40% of the viewport height. The header's "Clear workspace" shortens to
  "Clear" (its accessible name stays "Clear workspace").
- **Plots use the default aspect ratio**, like MATLAB's `plot` without `axis equal`, so the rotated
  square in the example looks stretched; MiniLab has no `axis` command.
- **Original visual design.** Neutral surfaces with a teal accent, a bracket-and-dots mark drawn as
  inline SVG, and no MathWorks names, logos or styling.
- **Tests beyond the spec.** Besides the required Playwright smoke test (`tests/e2e/smoke.spec.ts`),
  `tests/e2e/features.spec.ts` checks each interface behavior in the spec: Enter/Shift+Enter,
  arrow-key history, `clc` vs `clear`, error and warning colors, history click/double-click and
  persistence across reload, name insertion, the matrix view, the plot panel, every example from
  the keyboard, Escape on the menu, the Clear workspace button, theme toggling, and the narrow
  layout without horizontal scrolling. CI runs both, after Vitest and `npm run build`.
- **Golden cases** grew from 20 to 27 (seven new files), all written by hand, not produced by
  running MATLAB; the native and WebAssembly runners both pass all 27.

## Milestone 7: polish and deploy

- **Sanitizer job is strict.** CI builds with `-fsanitize=address,undefined -fno-sanitize-recover=all`,
  so any undefined behavior fails the test instead of only printing a report, and enables leak
  detection (`ASAN_OPTIONS=detect_leaks=1`) on Linux. Earlier local sanitizer runs did not use
  `-fno-sanitize-recover`; the suite was re-run with it before this milestone and passed with no
  reports. (macOS AddressSanitizer does not check for leaks, so leak checking happens in CI only.)
- **Benchmark numbers come from a separate Release build** (`build-release/`, `-O3`). The local
  `build/` directory used for development is a Debug build; timings from it were discarded.
  The benchmark reports the median of several runs and checks that both products match before
  timing. All three recorded runs are in `docs/benchmark-results.md`; the README quotes run 2
  (the middle 512x512 speedup of the three).
- **Deploy is defined but not yet run.** The `deploy` job uploads `web/dist` (from the `web` job,
  on `main` only) with `actions/upload-pages-artifact` and publishes it with
  `actions/deploy-pages`, after `native`, `sanitizers` and `web` pass. The repository has not been
  pushed, so the README uses `OWNER/REPO` placeholders for the badge and demo link.
- **README visuals were captured from the real app** with Playwright against `vite preview`
  (`docs/demo.gif`, 12 frames assembled with Pillow; `docs/screenshot-light.png`,
  `docs/screenshot-dark.png`).
