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
  `inv(A)`, but built-ins are Milestone 4. The `BuiltinRegistry` (with argument-count checks) is in
  place now with only `inv`; the rest of the minimum set arrives in Milestone 4.
- **Indexing is stubbed.** `A(1)` on a variable and `A(1) = v` raise
  `Indexing into variables is not supported yet.` / `Indexed assignment is not supported yet.`
  until Milestone 4.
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
