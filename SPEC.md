# MiniLab Build Spec

Oct 14, 2026 · @Nikitha Marium John

## How to use this doc

Save this doc as `SPEC.md` at the root of an empty repo, open Claude Code there, and start with the prompt below. Claude works one milestone at a time and stops for review after each.

```
Read SPEC.md fully. Then build Milestone 1 only. Follow the working rules in the spec. When the milestone's acceptance criteria all pass, stop and summarize what you built, what you tested, and anything you were unsure about.
```

For each later milestone, say `Build Milestone N.`

**Working rules for Claude**

1. Build one milestone at a time, in order. Do not start the next milestone until the current one passes every acceptance criterion.
2. Write tests alongside the code, not after. Every feature in the language spec gets at least one GoogleTest case.
3. Run the full test suite before declaring a milestone done. Paste the test summary in your milestone report.
4. Keep the C++ core free of any browser or UI code. The core must build and run as a native CLI on its own.
5. Use modern C++17. No raw `new` or `delete`; use `std::unique_ptr`, `std::vector`, and RAII.
6. Prefer clarity over cleverness. This code will be read in interviews, so every class should have a short header comment saying what it is for.
7. When the spec is ambiguous, pick the behavior MATLAB uses, note the decision in `DECISIONS.md`, and continue.
8. Commit after each working step with a clear message (`feat(parser): add operator precedence`).
9. Never invent benchmark numbers or test counts in the README. Only report numbers produced by actually running the code.

## Overview

MiniLab is a small MATLAB-style numerical language: a C++17 interpreter with a matrix engine, compiled to WebAssembly and run in a browser workspace with a command window, a variable panel, and a history panel. The name is a working title and can be changed.

**Goals**

- An interpreter written from scratch in C++17: lexer, recursive descent parser, AST, and a visitor-based evaluator
- A templated matrix engine with arithmetic, transpose, determinant, inverse, and Gaussian elimination
- Clear, MATLAB-style error messages for syntax errors, undefined variables, and dimension mismatches
- The same core running two ways, as a native command line tool and in the browser through WebAssembly
- A clean web interface that makes the project easy to demo in an interview in under a minute
- Strong test coverage, with results checked against known MATLAB outputs

**Non-goals**

- Full MATLAB compatibility. No cell arrays, structs, strings beyond simple display, or file I/O
- Control flow (`if`, `for`, `while`) and user-defined functions are stretch goals only, after Milestone 6
- Performance on par with BLAS or LAPACK. Correctness and readable code come first
- Any use of MathWorks logos, branding, or product names in the interface

## Tech stack and repo structure

| Layer | Choice | Why |
| --- | --- | --- |
| Core language | C++17 | Matches MathWorks' main stack |
| Build | CMake 3.20+ | Standard for C++, builds both native and WASM targets |
| Tests | GoogleTest (via CMake FetchContent) | Industry standard C++ test framework |
| Browser bridge | Emscripten with Embind | Compiles the same core to WebAssembly, no server needed |
| Frontend | React 18, TypeScript, Vite | Fast setup, typed interface to the core |
| Plotting | Plotly.js (react-plotly.js) | Renders `plot()` output with zoom and hover |
| CI | GitHub Actions | Runs native tests and builds the site on every push |
| Hosting | GitHub Pages or Vercel | Static site, free, one live demo link |

```
minilab/
  SPEC.md
  DECISIONS.md
  README.md
  CMakeLists.txt
  core/
    include/minilab/
      Matrix.hpp        # templated matrix engine
      Token.hpp
      Lexer.hpp
      Ast.hpp           # node class hierarchy
      Parser.hpp
      Value.hpp         # runtime value type
      Environment.hpp   # variable table
      Evaluator.hpp     # visitor that executes the AST
      Builtins.hpp      # zeros, ones, eye, inv, det, ...
      Errors.hpp        # MiniLabError and subclasses
      Formatter.hpp     # MATLAB-style display of values
      Interpreter.hpp   # facade: evaluate(source) -> Result
    src/                # matching .cpp files
  cli/
    main.cpp            # native REPL
  wasm/
    bindings.cpp        # Embind exports
  tests/
    test_matrix.cpp
    test_lexer.cpp
    test_parser.cpp
    test_evaluator.cpp
    test_builtins.cpp
    test_errors.cpp
    golden/             # input scripts + expected outputs
  web/
    package.json
    src/
      App.tsx
      engine/           # loads the WASM module, typed wrapper
      components/
        CommandWindow.tsx
        WorkspacePanel.tsx
        HistoryPanel.tsx
        MatrixView.tsx
        PlotPanel.tsx
        ExamplesMenu.tsx
  .github/workflows/ci.yml
```

## Language specification

Every value is a double-precision matrix; a scalar is a 1x1 matrix. Statements end at a newline, a comma, or a semicolon, and a semicolon suppresses display, exactly as in MATLAB.

**Example session the interpreter must handle**

```
>> A = [1 2; 3 4]
A =
     1     2
     3     4
>> B = A' * A;
>> x = inv(A) * [5; 6]
x =
   -4.0000
    4.5000
>> A .* A
ans =
     1     4
     9    16
>> v = 1:5
v =
     1     2     3     4     5
>> A * [1 2 3]
Error: Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).
```

**Grammar** (lowest precedence first)

```
program     := statement { (NEWLINE | ';' | ',') statement }
statement   := IDENT '=' expression | expression
expression  := range
range       := additive [ ':' additive [ ':' additive ] ]
additive    := multiplicative { ('+' | '-') multiplicative }
multiplicative := unary { ('*' | '/' | '.*' | './' | '\') unary }
unary       := ('-' | '+') unary | power
power       := postfix [ ('^' | '.^') unary ]
postfix     := primary { "'" | '(' args ')' }
primary     := NUMBER | IDENT | '(' expression ')' | matrix
matrix      := '[' [ row { (';' | NEWLINE) row } ] ']'
row         := expression { [','] expression }
args        := [ expression { ',' expression } ]
```

Notes for the parser

- `IDENT(args)` is a function call if `IDENT` is a built-in, and indexing if it is a variable. Resolve this in the evaluator, not the parser.
- Inside `[ ]`, whitespace separates elements, so `[1 -2]` is two elements but `[1 - 2]` is one. Handle this in the lexer by tracking bracket depth.
- `'` is transpose after an identifier, a number, `)`, `]`, or another `'`. Strings are out of scope, so `'` is never a quote.
- `%` starts a comment that runs to the end of the line.

**Operators**

| Operator | Meaning | Dimension rule |
| --- | --- | --- |
| `+` `-` | Add, subtract | Same size, or one operand is scalar |
| `*` | Matrix multiply | Inner dimensions agree, or one is scalar |
| `.*` `./` `.^` | Element-wise | Same size, or one is scalar |
| `/` | Divide | Scalar divisor only (matrix right-division is a stretch goal) |
| `\` | Left divide, `A\b` solves `Ax = b` | Rows of A equal rows of b, A square |
| `^` | Power | Scalar, or square matrix to a non-negative integer power |
| `'` | Transpose | Any |
| `a:b`, `a:s:b` | Range row vector | Scalar operands |
| `-x` | Negate | Any |

**Indexing**

- `A(i, j)` returns one element, using 1-based indices
- `A(i)` uses linear, column-major indexing like MATLAB
- `A(2, :)` and `A(:, 1)` return a row or column (`:` alone means all)
- `A(i, j) = value` assigns, and growing a matrix by assignment is a stretch goal
- Out-of-range access raises an error showing the index and the matrix size

**Built-in functions** (minimum set)

| Group | Functions |
| --- | --- |
| Construction | `zeros(m,n)`, `ones(m,n)`, `eye(n)`, `rand(m,n)` with a fixed seed option, `linspace(a,b,n)` |
| Shape | `size(A)`, `numel(A)`, `length(A)`, `reshape(A,m,n)` |
| Linear algebra | `det(A)`, `inv(A)`, `trace(A)`, `rank(A)`, `norm(v)` |
| Reductions | `sum(A)`, `mean(A)`, `max(A)`, `min(A)` (column-wise, like MATLAB) |
| Element-wise math | `abs`, `sqrt`, `exp`, `log`, `sin`, `cos`, `round` |
| Plotting | `plot(x, y)` returns plot data to the frontend; the CLI prints a notice instead |
| Workspace | `clear`, `who` |

Constants: `pi`, `e`, `Inf`, `NaN`. `ans` holds the result of the last expression that was not assigned.

**Display format**

- Integers display without decimals, right-aligned in columns
- Non-integers display with 4 decimal places
- An empty matrix displays as `[]`
- Display goes through one `Formatter` class so the CLI and the browser print the same text

**Errors**

All errors derive from `MiniLabError` and carry a message, plus a line and column when one exists.

| Error | Example message |
| --- | --- |
| Syntax | `Error: Unexpected ']' at line 1, column 8.` |
| Undefined name | `Error: Unrecognized function or variable 'xx'.` |
| Dimension mismatch | `Error: Arrays have incompatible sizes for this operation (2x2 + 3x1).` |
| Matrix multiply | `Error: Inner dimensions must agree (2x2 * 1x3).` |
| Singular matrix | `Warning: Matrix is singular to working precision.` (returns Inf values, does not stop) |
| Index | `Error: Index (3,1) exceeds matrix dimensions (2x2).` |
| Wrong arguments | `Error: Too many input arguments for 'eye'.` |

An error never crashes the session. The variable table stays as it was before the failing statement.

## C++ core architecture

Source text flows through four stages (lexer, parser, evaluator, formatter), all hidden behind one `Interpreter` facade that both the CLI and the WASM bindings call.

**Matrix engine** (`Matrix.hpp`)

- `template <typename T> class Matrix` with row-major `std::vector<T>` storage, `rows()`, `cols()`, and bounds-checked `operator()(i, j)`
- Operator overloads for `+`, `-`, `*`, unary `-`, and scalar versions of each
- Named methods for element-wise ops (`elementMul`, `elementDiv`, `elementPow`), plus `transpose()`, `determinant()`, `inverse()`, `solve(b)`, and `rank()`
- `determinant`, `inverse`, and `solve` use Gaussian elimination with partial pivoting; `inverse` reports singularity instead of dividing by zero
- Multiplication uses i-k-j loop order for cache locality, with a naive i-j-k version kept for the benchmark
- Throws `DimensionError` with both shapes in the message on any mismatch
- The interpreter uses `Matrix<double>`; the template exists so tests can also run on `Matrix<int>`

**Lexer** (`Lexer.hpp`)

- Turns source into a `std::vector<Token>`, each token with type, text, numeric value, line, and column
- Token types cover numbers (including `1e-3` and `.5`), identifiers, every operator in the spec, brackets, separators, newline, and end of input
- Tracks bracket depth to insert implicit commas between elements inside `[ ]`
- Decides whether `'` is a transpose from the previous token

**AST** (`Ast.hpp`)

- Abstract base `Expr` with `virtual Value accept(ExprVisitor&) const = 0`
- Node classes `NumberExpr`, `IdentExpr`, `MatrixExpr` (rows of child exprs), `UnaryExpr`, `BinaryExpr`, `RangeExpr`, `PostfixTransposeExpr`, `CallOrIndexExpr`, and `ColonExpr` (a bare `:` inside an index)
- Statements `AssignStmt`, `IndexAssignStmt`, and `ExprStmt`, each holding a `suppressOutput` flag
- Children held in `std::unique_ptr`

**Parser** (`Parser.hpp`)

- Hand-written recursive descent, one method per grammar rule
- Throws `SyntaxError` with the line and column of the offending token
- No parser generators

**Evaluator** (`Evaluator.hpp`)

- Implements `ExprVisitor`, so each node type has its own `visit` method; this is the main OOP talking point of the project
- Owns an `Environment`, a map from name to `Value`, plus `ans`
- Resolves `name(args)` to a built-in call or indexing at run time
- Runs each statement inside a copy-on-failure guard, so a failing statement leaves the environment unchanged

**Built-ins** (`Builtins.hpp`)

- A registry `std::unordered_map<std::string, BuiltinFn>` where each entry knows its name, minimum and maximum argument counts, and a function
- Argument count checks happen once in the registry, not in each function
- Adding a built-in is one registration line plus one function

**Interpreter facade** (`Interpreter.hpp`)

```cpp
struct OutputEntry { std::string kind; std::string name; std::string text; };
struct Result {
  bool ok;
  std::vector<OutputEntry> outputs;   // display text per statement
  std::optional<std::string> error;
  std::vector<std::string> warnings;
  std::optional<PlotData> plot;
};
class Interpreter {
public:
  Result evaluate(const std::string& source);
  std::vector<VariableInfo> variables() const;   // name, rows, cols, preview
  void clear();
};
```

## WebAssembly bridge

The browser runs the exact same C++ core, compiled with Emscripten, so there is no backend server and the demo works from a static link.

**Bindings** (`wasm/bindings.cpp`)

- Use Embind to expose a `MiniLabSession` class wrapping one `Interpreter`
- Methods `evaluate(source) -> string`, `variables() -> string`, and `clear()`
- Each method returns a JSON string, to keep the boundary simple and easy to type on the TypeScript side; use nlohmann/json via FetchContent
- Build flags `-sMODULARIZE=1 -sEXPORT_ES6=1 -sALLOW_MEMORY_GROWTH=1 -fexceptions`, with output going to `web/src/engine/minilab.js` and `minilab.wasm`

**JSON returned by `evaluate`**

```json
{
  "ok": true,
  "outputs": [
    { "kind": "value", "name": "x", "text": "x =\n   -4.0000\n    4.5000" }
  ],
  "warnings": [],
  "error": null,
  "plot": null
}
```

On failure, `ok` is false and `error` holds the message. `plot`, when present, is `{ "x": [...], "y": [...] }`.

**JSON returned by `variables`**

```json
[
  { "name": "A", "rows": 2, "cols": 2, "preview": "[1 2; 3 4]", "data": [[1, 2], [3, 4]] }
]
```

Include `data` only for matrices of 100 elements or fewer, so the panel stays fast.

**TypeScript wrapper** (`web/src/engine/`)

- `loadEngine(): Promise<Engine>` loads the module once and caches it
- `Engine` exposes typed `evaluate`, `variables`, and `clear` methods that parse the JSON into interfaces `EvalResult` and `VariableInfo`
- Every component talks to the engine only through this wrapper

## Frontend interface

The interface is a three-panel numerical workspace: a command window in the center, the variable workspace on the right, and command history on the left, with a plot panel that opens when `plot` is called.

**Layout (desktop)**

```
+----------------------------------------------------------------+
| MiniLab            [Examples v]  [Clear workspace]  [Light/Dark] |
+--------------+--------------------------------+----------------+
| History      | Command Window                 | Workspace      |
|              |                                |                |
| A = [1 2;..  | >> A = [1 2; 3 4]              | Name Size Value|
| B = A'*A;    | A =                            | A    2x2  [1 ..|
| inv(A)       |      1     2                   | B    2x2  [10..|
|              |      3     4                   | ans  2x1  [-4..|
|              | >> _                           |                |
|              +--------------------------------+                |
|              | Plot (shown after plot())      | Matrix view    |
+--------------+--------------------------------+----------------+
```

On screens under 900 px wide, the side panels collapse into tabs above the command window.

**Command Window** (`CommandWindow.tsx`)

- A scrolling transcript of input lines and outputs, in a monospace font
- An input line with a `>>` prompt; Enter runs, Shift+Enter adds a new line for multi-line input
- Up and Down arrows step through history, like a terminal
- Errors in a red tone, warnings in amber, output in the normal text color
- `clc` clears the transcript only; `clear` clears the variables

**Workspace panel** (`WorkspacePanel.tsx`)

- A table of Name, Size (`2x3`), and a short Value preview, refreshed after every command
- Clicking a row opens `MatrixView`, a grid of the full matrix with row and column numbers
- Clicking a variable name inserts it into the input line

**History panel** (`HistoryPanel.tsx`)

- Every command run this session, newest at the bottom
- Single click copies the command to the input line; double click runs it again
- History is kept in `localStorage` (wrapped in try/catch) so it survives a page reload

**Plot panel** (`PlotPanel.tsx`)

- Renders `plot(x, y)` output as a line chart with Plotly
- Shows only after the first `plot` call, with a close button

**Examples menu** (`ExamplesMenu.tsx`)

- Preloaded scripts that run in one click, which makes the interview demo fast
- Include at least: solving a linear system, a 2D rotation matrix applied to points, a sine wave plot, and an intentional dimension error that shows the error message

**Visual design**

- An original, clean look that does not copy any MathWorks product styling, logo, or icons
- System UI font for chrome, JetBrains Mono or another monospace font for the command window and matrices
- Light and dark themes through CSS variables, defaulting to the system setting
- A loading state while the WASM module downloads, and a clear message if it fails to load
- Keyboard accessible: the input line has focus on load, and all buttons work with Tab and Enter

## Testing, CI and deployment

Every language feature has a unit test, every built-in has a golden test against a known MATLAB result, and CI must be green before anything deploys.

**Unit tests** (GoogleTest, in `tests/`)

- `test_matrix` covers arithmetic, transpose, determinant against hand-computed values, inverse times original equals identity within 1e-9, solve, and every dimension error
- `test_lexer` covers numbers in all forms, implicit commas inside brackets, transpose versus other uses of `'`, and comments
- `test_parser` covers operator precedence (`2 + 3 * 4` is 14, `-2^2` is -4, `2^3^2` is 64), nested matrices, and syntax errors with correct line and column
- `test_evaluator` covers assignment, `ans`, semicolon suppression, indexing, and that a failing statement leaves variables unchanged
- `test_builtins` covers each built-in plus wrong argument counts
- `test_errors` checks the exact text of every error message in the spec

**Golden tests** (`tests/golden/`)

- Each case is a pair of files, `name.m` (input) and `name.out` (expected display text)
- Expected outputs come from known MATLAB behavior; record the source of each expected value in a comment at the top of the `.m` file
- A single test runner feeds every `.m` file through the interpreter and diffs the output
- At least 25 golden cases by Milestone 6

**Frontend tests**

- Vitest for the TypeScript engine wrapper and history logic
- One Playwright smoke test that loads the page, runs `A = [1 2; 3 4]`, and checks the workspace shows `A` as `2x2`

**CI** (`.github/workflows/ci.yml`)

1. Job `native`, on Ubuntu, configures with CMake, builds, and runs `ctest`
2. Job `sanitizers` builds with `-fsanitize=address,undefined` and runs the tests again
3. Job `web` sets up Emscripten (`mymindstorm/setup-emsdk`), builds the WASM module, runs `npm ci`, Vitest, and `npm run build`
4. Job `deploy` runs only on `main` after the others pass and publishes `web/dist` to GitHub Pages

**Benchmark**

- `cli/bench.cpp` times naive versus cache-friendly multiplication for 128, 256, and 512 square matrices
- Results go in the README exactly as measured, with the machine they ran on

## Milestones

Seven milestones, about 10 to 12 working days in total; each one ends with passing tests and a short report before the next begins.

**Milestone 1. Project setup and matrix engine** (days 1 to 2)

- [ ] CMake project builds a `minilab_core` library, the `minilab` CLI, and the test binary
- [ ] `Matrix<T>` supports every operation in the matrix engine section
- [ ] `test_matrix` passes, including all dimension errors
- [ ] CI job `native` is green

**Milestone 2. Lexer and parser** (days 3 to 4)

- [ ] Lexer produces correct tokens for every case in `test_lexer`
- [ ] Parser builds the AST for every grammar rule
- [ ] Precedence tests in `test_parser` pass
- [ ] Syntax errors report the correct line and column

**Milestone 3. Evaluator and CLI** (days 5 to 6)

- [ ] Visitor-based evaluator runs arithmetic, assignment, transpose, ranges, and `ans`
- [ ] `Formatter` prints values in MATLAB style, and semicolons suppress output
- [ ] Native CLI runs the example session from the language spec and matches it line for line
- [ ] A failing statement leaves the environment unchanged

**Milestone 4. Indexing, built-ins and errors** (days 7 to 8)

- [ ] Indexing and index assignment work, including `:`
- [ ] Every built-in in the minimum set works, through the registry
- [ ] Every error message in the spec matches exactly in `test_errors`
- [ ] At least 15 golden tests pass

**Milestone 5. WebAssembly bridge** (day 9)

- [ ] Emscripten build produces `minilab.js` and `minilab.wasm`
- [ ] A plain Node script can load the module, evaluate `A = [1 2; 3 4]`, and read the JSON shown in the bridge section
- [ ] CI job `web` builds the module

**Milestone 6. Frontend** (days 10 to 11)

- [ ] Command window, workspace, history, matrix view, plot panel, and examples menu all work as specified
- [ ] Light and dark themes, plus the narrow-screen layout
- [ ] Vitest and the Playwright smoke test pass
- [ ] At least 25 golden tests pass

**Milestone 7. Polish and deploy** (day 12)

- [ ] Sanitizer CI job is green
- [ ] Benchmark run, with real numbers in the README
- [ ] Site deployed to GitHub Pages from `main`
- [ ] README complete as specified below, with a screenshot or GIF of the interface

**Stretch goals** (only after Milestone 7)

- `if`, `for`, and `while` with `end`
- Script files and user-defined functions
- Matrix right division `A / B`
- LU decomposition as a separate built-in `lu(A)`, reused by `det`, `inv`, and `\`

## README and resume

The README is what a recruiter or engineer actually opens, so it leads with the live demo and a GIF, then explains the design in a few short sections.

**README sections for Claude to write**

1. One-line description, live demo link, CI badge
2. A GIF of running the examples menu in the browser
3. Quick start for the native CLI and the web app
4. Supported language features, with a short example of each
5. Architecture, a short paragraph per stage plus the class hierarchy of the AST
6. Testing approach and the current test and golden-case counts, taken from a real run
7. Benchmark table, measured, with the machine listed
8. Design decisions, linking to `DECISIONS.md`
9. Limitations and what is next

**Resume bullets** (fill each bracket only with a number from a real run)

- Built a MATLAB-style interpreter in C++17 with a hand-written lexer, recursive descent parser, and AST evaluated via the visitor pattern, compiled to WebAssembly and run in a React and TypeScript web workspace
- Implemented a templated matrix engine with \[N\] built-in functions, Gaussian elimination with partial pivoting, and MATLAB-style dimension error reporting; cache-friendly multiplication ran \[X\]x faster than the naive version at 512x512
- Validated correctness with \[X\] GoogleTest cases and \[Y\] golden tests against MATLAB reference outputs, with address and undefined-behavior sanitizers in GitHub Actions CI

**Before the interview, be ready to explain**

- Why the visitor pattern, and what adding a new node type costs
- How the lexer tells transpose apart from other uses of `'`, and how it handles `[1 -2]`
- Why partial pivoting matters for numerical stability
- Why the core has no UI code, and how the same code runs in the CLI and the browser
