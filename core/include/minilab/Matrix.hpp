#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "minilab/Errors.hpp"

namespace minilab {

// Matrix<T> is the dense matrix engine behind every MiniLab value. Storage is
// a row-major std::vector<T>. Arithmetic follows MATLAB rules: a 1x1 operand
// acts as a scalar and is broadcast, and any other shape mismatch throws a
// DimensionError that names both shapes.
//
// Element access through operator() takes 0-based indices (C++ convention)
// and is bounds-checked; the IndexError message reports 1-based positions so
// the interpreter can surface it to users unchanged.
//
// determinant(), inverse(), solve() and rank() use Gaussian elimination with
// partial pivoting and are only available for floating-point T. The
// interpreter uses Matrix<double>; Matrix<int> exists so tests can check the
// integer-exact operations.
template <typename T>
class Matrix {
public:
    using value_type = T;

    // An empty 0x0 matrix, displayed as [] by MATLAB.
    Matrix() = default;

    Matrix(std::size_t rows, std::size_t cols, T fill = T{})
        : rows_(rows), cols_(cols), data_(rows * cols, fill) {}

    // Builds a matrix from nested rows, e.g. Matrix<double>{{1, 2}, {3, 4}}.
    // All rows must have the same length.
    Matrix(std::initializer_list<std::initializer_list<T>> rows) {
        rows_ = rows.size();
        cols_ = rows_ == 0 ? 0 : rows.begin()->size();
        data_.reserve(rows_ * cols_);
        for (const auto& row : rows) {
            if (row.size() != cols_) throw concatenationError();
            data_.insert(data_.end(), row.begin(), row.end());
        }
        if (cols_ == 0) rows_ = 0;  // [ [] ] collapses to the empty matrix
    }

    static Matrix identity(std::size_t n) {
        Matrix result(n, n);
        for (std::size_t i = 0; i < n; ++i) result.data_[i * n + i] = T{1};
        return result;
    }

    static Matrix scalar(T value) { return Matrix(1, 1, value); }

    // Horizontal concatenation [a, b, ...]. Empty parts are skipped, as in
    // MATLAB; the rest must all have the same number of rows.
    static Matrix horzcat(const std::vector<Matrix>& parts) {
        std::vector<const Matrix*> kept = nonEmpty(parts);
        if (kept.empty()) return Matrix();
        const std::size_t rows = kept.front()->rows_;
        std::size_t cols = 0;
        for (const Matrix* p : kept) {
            if (p->rows_ != rows) throw concatenationError();
            cols += p->cols_;
        }
        Matrix result(rows, cols);
        std::size_t offset = 0;
        for (const Matrix* p : kept) {
            for (std::size_t i = 0; i < rows; ++i) {
                std::copy_n(&p->data_[i * p->cols_], p->cols_, &result.data_[i * cols + offset]);
            }
            offset += p->cols_;
        }
        return result;
    }

    // Vertical concatenation [a; b; ...]. Empty parts are skipped; the rest
    // must all have the same number of columns.
    static Matrix vertcat(const std::vector<Matrix>& parts) {
        std::vector<const Matrix*> kept = nonEmpty(parts);
        if (kept.empty()) return Matrix();
        const std::size_t cols = kept.front()->cols_;
        std::size_t rows = 0;
        for (const Matrix* p : kept) {
            if (p->cols_ != cols) throw concatenationError();
            rows += p->rows_;
        }
        Matrix result(rows, cols);
        auto out = result.data_.begin();
        for (const Matrix* p : kept) out = std::copy(p->data_.begin(), p->data_.end(), out);
        return result;
    }

    // ---- Shape ------------------------------------------------------------

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }
    std::size_t numel() const { return data_.size(); }
    bool isEmpty() const { return data_.empty(); }
    bool isScalar() const { return rows_ == 1 && cols_ == 1; }
    bool isSquare() const { return rows_ == cols_; }

    // "2x3", the shape format used in every error message.
    std::string shapeString() const {
        return std::to_string(rows_) + "x" + std::to_string(cols_);
    }

    // ---- Element access ---------------------------------------------------

    T& operator()(std::size_t i, std::size_t j) {
        checkBounds(i, j);
        return data_[i * cols_ + j];
    }

    const T& operator()(std::size_t i, std::size_t j) const {
        checkBounds(i, j);
        return data_[i * cols_ + j];
    }

    // Row-major backing storage, for formatters and bindings.
    const std::vector<T>& data() const { return data_; }

    friend bool operator==(const Matrix& a, const Matrix& b) {
        return a.rows_ == b.rows_ && a.cols_ == b.cols_ && a.data_ == b.data_;
    }
    friend bool operator!=(const Matrix& a, const Matrix& b) { return !(a == b); }

    // ---- Arithmetic -------------------------------------------------------

    friend Matrix operator+(const Matrix& a, const Matrix& b) {
        return a.elementwise(b, "+", [](T x, T y) { return x + y; });
    }

    friend Matrix operator-(const Matrix& a, const Matrix& b) {
        return a.elementwise(b, "-", [](T x, T y) { return x - y; });
    }

    // Matrix product. A 1x1 operand on either side scales the other.
    friend Matrix operator*(const Matrix& a, const Matrix& b) {
        if (a.isScalar()) return b * a.data_[0];
        if (b.isScalar()) return a * b.data_[0];
        return a.multiply(b);
    }

    Matrix operator-() const {
        return map([](T x) { return -x; });
    }

    friend Matrix operator+(const Matrix& a, T s) { return a.map([s](T x) { return x + s; }); }
    friend Matrix operator+(T s, const Matrix& a) { return a.map([s](T x) { return s + x; }); }
    friend Matrix operator-(const Matrix& a, T s) { return a.map([s](T x) { return x - s; }); }
    friend Matrix operator-(T s, const Matrix& a) { return a.map([s](T x) { return s - x; }); }
    friend Matrix operator*(const Matrix& a, T s) { return a.map([s](T x) { return x * s; }); }
    friend Matrix operator*(T s, const Matrix& a) { return a.map([s](T x) { return s * x; }); }
    friend Matrix operator/(const Matrix& a, T s) { return a.map([s](T x) { return x / s; }); }

    Matrix elementMul(const Matrix& b) const {
        return elementwise(b, ".*", [](T x, T y) { return x * y; });
    }

    Matrix elementDiv(const Matrix& b) const {
        return elementwise(b, "./", [](T x, T y) { return x / y; });
    }

    Matrix elementPow(const Matrix& b) const {
        return elementwise(b, ".^", [](T x, T y) {
            return static_cast<T>(std::pow(x, y));
        });
    }

    // Cache-friendly product using i-k-j loop order: the innermost loop walks
    // a row of `b` and a row of the result contiguously.
    Matrix multiply(const Matrix& b) const {
        requireInnerDimensions(b);
        Matrix result(rows_, b.cols_);
        const std::size_t n = b.cols_;
        for (std::size_t i = 0; i < rows_; ++i) {
            T* out = &result.data_[i * n];
            for (std::size_t k = 0; k < cols_; ++k) {
                const T aik = data_[i * cols_ + k];
                const T* brow = &b.data_[k * n];
                for (std::size_t j = 0; j < n; ++j) out[j] += aik * brow[j];
            }
        }
        return result;
    }

    // Textbook i-j-k product, kept only as the benchmark baseline. The inner
    // loop strides down a column of `b`, which is slow for large matrices.
    Matrix multiplyNaive(const Matrix& b) const {
        requireInnerDimensions(b);
        Matrix result(rows_, b.cols_);
        for (std::size_t i = 0; i < rows_; ++i) {
            for (std::size_t j = 0; j < b.cols_; ++j) {
                T sum{};
                for (std::size_t k = 0; k < cols_; ++k) {
                    sum += data_[i * cols_ + k] * b.data_[k * b.cols_ + j];
                }
                result.data_[i * b.cols_ + j] = sum;
            }
        }
        return result;
    }

    // Square matrix to a non-negative integer power, by repeated squaring.
    // power(0) is the identity.
    Matrix power(unsigned long long exponent) const {
        requireSquare();
        Matrix result = identity(rows_);
        Matrix base = *this;
        while (exponent > 0) {
            if (exponent & 1u) result = result.multiply(base);
            exponent >>= 1u;
            if (exponent > 0) base = base.multiply(base);
        }
        return result;
    }

    Matrix transpose() const {
        Matrix result(cols_, rows_);
        for (std::size_t i = 0; i < rows_; ++i) {
            for (std::size_t j = 0; j < cols_; ++j) {
                result.data_[j * rows_ + i] = data_[i * cols_ + j];
            }
        }
        return result;
    }

    // ---- Linear algebra (floating point only) -----------------------------

    // Determinant by Gaussian elimination with partial pivoting: the product
    // of the pivots, with the sign flipped once per row swap. det([]) is 1,
    // as in MATLAB.
    T determinant() const {
        requireFloatingPoint();
        requireSquare();
        Matrix a = *this;
        const std::size_t n = rows_;
        T det{1};
        for (std::size_t k = 0; k < n; ++k) {
            const std::size_t p = a.pivotRow(k, k);
            const T pivot = a.data_[p * n + k];
            if (pivot == T{0}) return T{0};
            if (p != k) {
                a.swapRows(p, k);
                det = -det;
            }
            det *= pivot;
            a.eliminateBelow(k, k);
        }
        return det;
    }

    // Solves A * X = B for X, where B may have several columns. Uses
    // elimination with partial pivoting on the augmented system [A | B],
    // then back substitution. Throws SingularMatrixError if a pivot is
    // negligible relative to the size of A.
    Matrix solve(const Matrix& b) const {
        requireFloatingPoint();
        requireSquare();
        if (b.rows_ != rows_) {
            throw DimensionError("Matrix dimensions must agree (" + shapeString() +
                                 " \\ " + b.shapeString() + ").");
        }
        const std::size_t n = rows_;
        const std::size_t m = b.cols_;
        Matrix a = *this;
        Matrix x = b;
        const T tol = singularityTolerance();

        for (std::size_t k = 0; k < n; ++k) {
            const std::size_t p = a.pivotRow(k, k);
            if (std::abs(a.data_[p * n + k]) <= tol) {
                throw SingularMatrixError("Matrix is singular to working precision.");
            }
            if (p != k) {
                a.swapRows(p, k);
                x.swapRows(p, k);
            }
            for (std::size_t i = k + 1; i < n; ++i) {
                const T factor = a.data_[i * n + k] / a.data_[k * n + k];
                if (factor == T{0}) continue;
                for (std::size_t j = k; j < n; ++j) a.data_[i * n + j] -= factor * a.data_[k * n + j];
                for (std::size_t j = 0; j < m; ++j) x.data_[i * m + j] -= factor * x.data_[k * m + j];
            }
        }

        for (std::size_t k = n; k-- > 0;) {
            for (std::size_t j = 0; j < m; ++j) {
                T sum = x.data_[k * m + j];
                for (std::size_t c = k + 1; c < n; ++c) sum -= a.data_[k * n + c] * x.data_[c * m + j];
                x.data_[k * m + j] = sum / a.data_[k * n + k];
            }
        }
        return x;
    }

    // Inverse, computed as the solution of A * X = I.
    Matrix inverse() const {
        requireFloatingPoint();
        requireSquare();
        return solve(identity(rows_));
    }

    // Rank, counted as the number of pivots above a tolerance while reducing
    // to row echelon form. Works for any shape.
    std::size_t rank() const {
        requireFloatingPoint();
        Matrix a = *this;
        const T tol = singularityTolerance();
        std::size_t r = 0;
        for (std::size_t c = 0; c < cols_ && r < rows_; ++c) {
            const std::size_t p = a.pivotRow(r, c);
            if (std::abs(a.data_[p * cols_ + c]) <= tol) continue;
            a.swapRows(p, r);
            a.eliminateBelow(r, c);
            ++r;
        }
        return r;
    }

    // ---- Generic element-wise helpers ------------------------------------

    // Applies f to every element, keeping the shape.
    template <typename F>
    Matrix map(F f) const {
        Matrix result(rows_, cols_);
        std::transform(data_.begin(), data_.end(), result.data_.begin(), f);
        return result;
    }

    // Applies a binary op element by element, broadcasting a 1x1 operand.
    // `symbol` names the operation in the DimensionError message.
    template <typename F>
    Matrix elementwise(const Matrix& b, const char* symbol, F f) const {
        if (b.isScalar() && !isScalar()) {
            const T s = b.data_[0];
            return map([&](T x) { return f(x, s); });
        }
        if (isScalar() && !b.isScalar()) {
            const T s = data_[0];
            return b.map([&](T y) { return f(s, y); });
        }
        if (rows_ != b.rows_ || cols_ != b.cols_) {
            throw DimensionError("Arrays have incompatible sizes for this operation (" +
                                 shapeString() + " " + symbol + " " + b.shapeString() + ").");
        }
        Matrix result(rows_, cols_);
        std::transform(data_.begin(), data_.end(), b.data_.begin(), result.data_.begin(), f);
        return result;
    }

private:
    static DimensionError concatenationError() {
        return DimensionError("Dimensions of arrays being concatenated are not consistent.");
    }

    static std::vector<const Matrix*> nonEmpty(const std::vector<Matrix>& parts) {
        std::vector<const Matrix*> kept;
        for (const Matrix& p : parts) {
            if (!p.isEmpty()) kept.push_back(&p);
        }
        return kept;
    }

    void checkBounds(std::size_t i, std::size_t j) const {
        if (i >= rows_ || j >= cols_) {
            throw IndexError("Index (" + std::to_string(i + 1) + "," + std::to_string(j + 1) +
                             ") exceeds matrix dimensions (" + shapeString() + ").");
        }
    }

    void requireInnerDimensions(const Matrix& b) const {
        if (cols_ != b.rows_) {
            throw DimensionError(
                "Incorrect dimensions for matrix multiplication. Inner dimensions must agree (" +
                shapeString() + " * " + b.shapeString() + ").");
        }
    }

    void requireSquare() const {
        if (!isSquare()) {
            throw DimensionError("Matrix must be square (" + shapeString() + ").");
        }
    }

    static constexpr void requireFloatingPoint() {
        static_assert(std::is_floating_point_v<T>,
                      "determinant, inverse, solve and rank need a floating-point Matrix");
    }

    // Pivots smaller than this are treated as zero: max(m, n) * eps * the
    // largest absolute entry, a scale-aware threshold similar to MATLAB's.
    T singularityTolerance() const {
        T largest{0};
        for (const T& v : data_) largest = std::max(largest, static_cast<T>(std::abs(v)));
        return static_cast<T>(std::max(rows_, cols_)) * std::numeric_limits<T>::epsilon() * largest;
    }

    // Row index in [startRow, rows) holding the largest |value| in column col.
    std::size_t pivotRow(std::size_t startRow, std::size_t col) const {
        std::size_t best = startRow;
        for (std::size_t i = startRow + 1; i < rows_; ++i) {
            if (std::abs(data_[i * cols_ + col]) > std::abs(data_[best * cols_ + col])) best = i;
        }
        return best;
    }

    void swapRows(std::size_t r1, std::size_t r2) {
        if (r1 == r2) return;
        std::swap_ranges(data_.begin() + static_cast<std::ptrdiff_t>(r1 * cols_),
                         data_.begin() + static_cast<std::ptrdiff_t>((r1 + 1) * cols_),
                         data_.begin() + static_cast<std::ptrdiff_t>(r2 * cols_));
    }

    // Subtracts multiples of the pivot row from every row below it so that
    // column `col` becomes zero under the pivot at (row, col).
    void eliminateBelow(std::size_t row, std::size_t col) {
        const T pivot = data_[row * cols_ + col];
        for (std::size_t i = row + 1; i < rows_; ++i) {
            const T factor = data_[i * cols_ + col] / pivot;
            if (factor == T{0}) continue;
            for (std::size_t j = col; j < cols_; ++j) {
                data_[i * cols_ + j] -= factor * data_[row * cols_ + j];
            }
        }
    }

    std::size_t rows_ = 0;
    std::size_t cols_ = 0;
    std::vector<T> data_;
};

// The interpreter's value type; compiled once in the core library.
extern template class Matrix<double>;

}  // namespace minilab
