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
