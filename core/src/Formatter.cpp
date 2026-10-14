#include "minilab/Formatter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace minilab {

namespace {

enum class Style { Integer, Fixed, Exponent };

std::string printf1(const char* format, double v) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, format, v);
    return buffer;
}

std::string nonFinite(double v) {
    if (std::isnan(v)) return "NaN";
    return v > 0 ? "Inf" : "-Inf";
}

bool isInteger(double v) { return std::isfinite(v) && v == std::floor(v); }

// Chooses one style for the whole matrix from its finite elements.
Style chooseStyle(const std::vector<double>& data) {
    bool allIntegers = true;
    double maxAbs = 0.0;
    for (double v : data) {
        if (!std::isfinite(v)) continue;
        allIntegers = allIntegers && isInteger(v);
        maxAbs = std::max(maxAbs, std::abs(v));
    }
    if (allIntegers) return maxAbs >= 1e9 ? Style::Exponent : Style::Integer;
    if (maxAbs >= 1000.0 || maxAbs < 0.001) return Style::Exponent;
    return Style::Fixed;
}

std::string formatElement(double v, Style style) {
    if (!std::isfinite(v)) return nonFinite(v);
    if (v == 0.0) return "0";  // also turns -0 into 0, as MATLAB does
    switch (style) {
        case Style::Integer: return printf1("%.0f", v);
        case Style::Fixed: return printf1("%.4f", v);
        case Style::Exponent: return printf1("%.4e", v);
    }
    return "";
}

// Integer columns are 6 wide up to 999 and 12 wide beyond, and fixed columns
// 10 wide, as in MATLAB; each widens if needed to keep a two-space gap.
// Exponent columns keep a three-space gap.
std::size_t columnWidth(const std::vector<double>& data, Style style,
                        const std::vector<std::string>& cells) {
    std::size_t longest = 0;
    for (const std::string& c : cells) longest = std::max(longest, c.size());
    if (style == Style::Integer) {
        double maxAbs = 0.0;
        for (double v : data) {
            if (std::isfinite(v)) maxAbs = std::max(maxAbs, std::abs(v));
        }
        return std::max(maxAbs < 1000.0 ? std::size_t{6} : std::size_t{12}, longest + 2);
    }
    if (style == Style::Fixed) return std::max(std::size_t{10}, longest + 2);
    return longest + 3;
}

std::string shortNumber(double v) {
    if (!std::isfinite(v)) return nonFinite(v);
    if (v == 0.0) return "0";
    if (isInteger(v) && std::abs(v) < 1e9) return printf1("%.0f", v);
    if (std::abs(v) >= 1000.0 || std::abs(v) < 0.001) return printf1("%.4e", v);
    return printf1("%.4f", v);
}

}  // namespace

std::string Formatter::formatNamed(const std::string& name, const Matrix<double>& value) {
    return name + " =\n" + formatMatrix(value);
}

std::string Formatter::formatMatrix(const Matrix<double>& value) {
    if (value.isEmpty()) return "     []";

    const std::vector<double>& data = value.data();
    const Style style = chooseStyle(data);
    std::vector<std::string> cells;
    cells.reserve(data.size());
    for (double v : data) cells.push_back(formatElement(v, style));
    const std::size_t width = columnWidth(data, style, cells);

    std::string out;
    for (std::size_t i = 0; i < value.rows(); ++i) {
        if (i > 0) out += '\n';
        for (std::size_t j = 0; j < value.cols(); ++j) {
            const std::string& cell = cells[i * value.cols() + j];
            out.append(width - cell.size(), ' ');
            out += cell;
        }
    }
    return out;
}

std::string Formatter::formatError(const std::string& message) { return "Error: " + message; }

std::string Formatter::formatWarning(const std::string& message) {
    return "Warning: " + message;
}

std::string Formatter::preview(const Matrix<double>& value) {
    if (value.isEmpty()) return "[]";
    if (value.isScalar()) return shortNumber(value(0, 0));
    if (value.numel() > 10) return value.shapeString() + " double";
    std::string out = "[";
    for (std::size_t i = 0; i < value.rows(); ++i) {
        if (i > 0) out += "; ";
        for (std::size_t j = 0; j < value.cols(); ++j) {
            if (j > 0) out += ' ';
            out += shortNumber(value(i, j));
        }
    }
    return out + "]";
}

}  // namespace minilab
