#pragma once

#include <optional>
#include <stdexcept>
#include <string>

namespace minilab {

// MiniLabError is the root of every error the core raises. It carries the
// user-facing message (without the "Error: " prefix, which the display layer
// adds) and, when the error comes from source text, a 1-based line and column.
class MiniLabError : public std::runtime_error {
public:
    explicit MiniLabError(const std::string& message,
                          std::optional<int> line = std::nullopt,
                          std::optional<int> column = std::nullopt);

    std::optional<int> line() const { return line_; }
    std::optional<int> column() const { return column_; }

private:
    std::optional<int> line_;
    std::optional<int> column_;
};

// SyntaxError signals source text the lexer or parser cannot accept. The
// message already includes the location, e.g. "Unexpected ']' at line 1,
// column 8."; line() and column() hold the same position.
class SyntaxError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

// DimensionError signals that operand shapes do not fit an operation,
// e.g. adding a 2x2 to a 3x1. The message always names the shapes involved.
class DimensionError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

// IndexError signals an element access outside a matrix's bounds.
class IndexError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

// SingularMatrixError signals that a matrix could not be inverted or used to
// solve a system because it is singular to working precision. The evaluator
// turns this into a MATLAB-style warning rather than stopping execution.
class SingularMatrixError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

// UndefinedNameError signals a name that is neither a variable nor a
// built-in function.
class UndefinedNameError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

// ArgumentError signals a built-in called with the wrong number or kind of
// arguments.
class ArgumentError : public MiniLabError {
public:
    using MiniLabError::MiniLabError;
};

}  // namespace minilab
