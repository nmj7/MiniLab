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
