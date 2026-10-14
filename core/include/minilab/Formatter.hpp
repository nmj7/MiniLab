#pragma once

#include <string>

#include "minilab/Matrix.hpp"

namespace minilab {

// Formatter produces every piece of user-visible text, so the native CLI and
// the browser print exactly the same thing. It follows MATLAB's compact
// "format short" display:
//
//   * If every finite element is an integer, elements print without decimals,
//     right-aligned in 6-character columns (12 once any value reaches 1000).
//   * Otherwise elements print with 4 decimals in columns of at least 10
//     characters; an exact zero prints as "0".
//   * Values of 1e9 and above (integers), or 1000 and above or below 0.001
//     (non-integers), switch to exponent notation such as 1.2346e+04.
//   * Inf, -Inf and NaN print as words; an empty matrix prints as [].
class Formatter {
public:
    // "x =\n     1     2" -- the display of a named value.
    static std::string formatNamed(const std::string& name, const Matrix<double>& value);

    // The matrix body alone, one line per row, without a trailing newline.
    static std::string formatMatrix(const Matrix<double>& value);

    // "Error: <message>" and "Warning: <message>".
    static std::string formatError(const std::string& message);
    static std::string formatWarning(const std::string& message);

    // A one-line summary for the workspace panel: "[1 2; 3 4]" for small
    // matrices, "5" for scalars, "[]" when empty, "10x10 double" otherwise.
    static std::string preview(const Matrix<double>& value);
};

}  // namespace minilab
