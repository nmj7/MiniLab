#pragma once

#include <utility>

#include "minilab/Matrix.hpp"

namespace minilab {

// Value is the runtime result of evaluating a MiniLab expression. Every value
// is a double-precision matrix; a scalar is a 1x1 matrix. It is a separate
// type from Matrix<double> so the evaluator's interface stays stable if values
// later carry more than a matrix.
class Value {
public:
    Value() = default;
    explicit Value(Matrix<double> matrix) : matrix_(std::move(matrix)) {}

    static Value scalar(double v) { return Value(Matrix<double>::scalar(v)); }

    const Matrix<double>& matrix() const { return matrix_; }

private:
    Matrix<double> matrix_;
};

}  // namespace minilab
