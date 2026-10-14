// Unit tests for Formatter: MATLAB "format short" display of integers,
// decimals, exponents, Inf/NaN and empties, plus error text and previews.
#include <gtest/gtest.h>

#include <limits>

#include "minilab/Formatter.hpp"

using minilab::Formatter;
using M = minilab::Matrix<double>;

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
}  // namespace

TEST(FormatterIntegers, SpecSessionMatrices) {
    EXPECT_EQ(Formatter::formatNamed("A", M{{1, 2}, {3, 4}}), "A =\n     1     2\n     3     4");
    EXPECT_EQ(Formatter::formatNamed("ans", M{{1, 4}, {9, 16}}),
              "ans =\n     1     4\n     9    16");
    EXPECT_EQ(Formatter::formatMatrix(M{{1, 2, 3, 4, 5}}), "     1     2     3     4     5");
}

TEST(FormatterIntegers, Scalars) {
    EXPECT_EQ(Formatter::formatNamed("x", M::scalar(5)), "x =\n     5");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(-7)), "    -7");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(0)), "     0");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(-0.0)), "     0");
}

TEST(FormatterIntegers, ColumnWidthGrowsAtOneThousand) {
    EXPECT_EQ(Formatter::formatMatrix(M{{100, 2}}), "   100     2");
    EXPECT_EQ(Formatter::formatMatrix(M{{-100, 2}}), "  -100     2");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(1024)), "        1024");
    EXPECT_EQ(Formatter::formatMatrix(M{{1000, 2}}), "        1000           2");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(123456789)), "   123456789");
}

TEST(FormatterDecimals, FourDecimalPlaces) {
    EXPECT_EQ(Formatter::formatNamed("x", M{{-4}, {4.5}}), "x =\n   -4.0000\n    4.5000");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(0.1 + 0.2)), "    0.3000");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(3.14159265)), "    3.1416");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(123.456)), "  123.4560");
    EXPECT_EQ(Formatter::formatMatrix(M{{1.5, 12.5}}), "    1.5000   12.5000");
}

TEST(FormatterDecimals, ExactZeroPrintsAsZero) {
    EXPECT_EQ(Formatter::formatMatrix(M{{0, 0.5}}), "         0    0.5000");
}

TEST(FormatterDecimals, ExponentForLargeOrTinyValues) {
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(1234.5)), "   1.2345e+03");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(0.0001234)), "   1.2340e-04");
    EXPECT_EQ(Formatter::formatMatrix(M::scalar(1e10)), "   1.0000e+10");
}

TEST(FormatterSpecialValues, InfAndNaN) {
    EXPECT_EQ(Formatter::formatMatrix(M{{1, kInf}}), "     1   Inf");
    EXPECT_EQ(Formatter::formatMatrix(M{{-kInf, 2}}), "  -Inf     2");
    EXPECT_EQ(Formatter::formatMatrix(M{{1.5, kNaN}}), "    1.5000       NaN");
    EXPECT_EQ(Formatter::formatMatrix(M{{kInf, kInf}, {kInf, kInf}}), "   Inf   Inf\n   Inf   Inf");
}

TEST(FormatterSpecialValues, Empty) {
    EXPECT_EQ(Formatter::formatNamed("e", M()), "e =\n     []");
    EXPECT_EQ(Formatter::formatMatrix(M(1, 0)), "     []");
}

TEST(FormatterMessages, Prefixes) {
    EXPECT_EQ(Formatter::formatError("Bad thing."), "Error: Bad thing.");
    EXPECT_EQ(Formatter::formatWarning("Careful."), "Warning: Careful.");
}

TEST(FormatterPreview, ShortForms) {
    EXPECT_EQ(Formatter::preview(M{{1, 2}, {3, 4}}), "[1 2; 3 4]");
    EXPECT_EQ(Formatter::preview(M::scalar(5)), "5");
    EXPECT_EQ(Formatter::preview(M::scalar(0.25)), "0.2500");
    EXPECT_EQ(Formatter::preview(M{{-4}, {4.5}}), "[-4; 4.5000]");
    EXPECT_EQ(Formatter::preview(M()), "[]");
    EXPECT_EQ(Formatter::preview(M(3, 4)), "3x4 double");
    EXPECT_EQ(Formatter::preview(M{{kInf, kNaN}}), "[Inf NaN]");
}
