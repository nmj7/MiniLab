// Checks the exact text of every error and warning message in the spec's
// error table, as the user sees it through the Interpreter, plus the
// guarantees that errors never crash the session or change variables.
#include <gtest/gtest.h>

#include <string>

#include "minilab/Errors.hpp"
#include "minilab/Interpreter.hpp"
#include "minilab/Parser.hpp"

using namespace minilab;

namespace {

std::string errorText(Interpreter& interp, const std::string& source) {
    const Result r = interp.evaluate(source);
    EXPECT_FALSE(r.ok) << source;
    return r.error.value_or("<no error>");
}

std::string errorText(const std::string& source) {
    Interpreter interp;
    return errorText(interp, source);
}

}  // namespace

// ---- The spec's error table, row by row -----------------------------------------

TEST(SpecErrors, Syntax) {
    EXPECT_EQ(errorText("y = (1+]"), "Error: Unexpected ']' at line 1, column 8.");
}

TEST(SpecErrors, UndefinedName) {
    EXPECT_EQ(errorText("xx"), "Error: Unrecognized function or variable 'xx'.");
}

TEST(SpecErrors, DimensionMismatch) {
    EXPECT_EQ(errorText("[1 2; 3 4] + [1; 2; 3]"),
              "Error: Arrays have incompatible sizes for this operation (2x2 + 3x1).");
}

TEST(SpecErrors, MatrixMultiply) {
    // The spec's table says "Inner dimensions must agree (2x2 * 1x3)." and its
    // example session prefixes that with "Incorrect dimensions for matrix
    // multiplication."; the session wording is used (see DECISIONS.md).
    const std::string text = errorText("[1 2; 3 4] * [1 2 3]");
    EXPECT_EQ(text,
              "Error: Incorrect dimensions for matrix multiplication. Inner dimensions must agree "
              "(2x2 * 1x3).");
    EXPECT_NE(text.find("Inner dimensions must agree (2x2 * 1x3)."), std::string::npos);
}

TEST(SpecErrors, SingularMatrixWarnsAndContinues) {
    Interpreter interp;
    const Result r = interp.evaluate("X = inv([1 2; 2 4]); y = 1");
    EXPECT_TRUE(r.ok);  // a warning does not stop execution
    ASSERT_EQ(r.warnings.size(), 1u);
    EXPECT_EQ(r.warnings[0], "Warning: Matrix is singular to working precision.");
    ASSERT_EQ(r.outputs.size(), 1u);
    EXPECT_EQ(r.outputs[0].name, "y");
    EXPECT_EQ(interp.variables()[0].preview, "[Inf Inf; Inf Inf]");
}

TEST(SpecErrors, IndexOutOfRange) {
    Interpreter interp;
    interp.evaluate("A = [1 2; 3 4];");
    EXPECT_EQ(errorText(interp, "A(3, 1)"), "Error: Index (3,1) exceeds matrix dimensions (2x2).");
}

TEST(SpecErrors, WrongArguments) {
    EXPECT_EQ(errorText("eye(1, 2, 3)"), "Error: Too many input arguments for 'eye'.");
}

// ---- Other messages MiniLab raises (wording recorded in DECISIONS.md) ---------------

TEST(OtherErrors, Messages) {
    Interpreter interp;
    interp.evaluate("A = [1 2; 3 4]; v = 1:3;");
    EXPECT_EQ(errorText(interp, "A(5)"), "Error: Index (5) exceeds matrix dimensions (2x2).");
    EXPECT_EQ(errorText(interp, "A(0, 1)"),
              "Error: Index in position 1 is invalid. Array indices must be positive integers.");
    EXPECT_EQ(errorText(interp, "A(1, 1.5)"),
              "Error: Index in position 2 is invalid. Array indices must be positive integers.");
    EXPECT_EQ(errorText(interp, "A(1, 1, 1)"),
              "Error: Only one or two indices are supported, as in A(i) or A(i, j).");
    EXPECT_EQ(errorText(interp, "A(1, :) = [1 2 3]"),
              "Error: Unable to perform assignment because the left side is 1x2 and the right "
              "side is 1x3.");
    EXPECT_EQ(errorText(interp, "inv()"), "Error: Not enough input arguments for 'inv'.");
    EXPECT_EQ(errorText(interp, "x = clear"), "Error: Too many output arguments for 'clear'.");
    EXPECT_EQ(errorText(interp, "[1 2; 3]"),
              "Error: Dimensions of arrays being concatenated are not consistent.");
    EXPECT_EQ(errorText(interp, "A / A"),
              "Error: Right division requires a scalar divisor (2x2 / 2x2).");
    EXPECT_EQ(errorText(interp, "v ^ 2"),
              "Error: Incorrect dimensions for raising a matrix to a power (1x3 ^ 1x1). Use .^ "
              "for element-wise power.");
    EXPECT_EQ(errorText(interp, "A ^ 0.5"),
              "Error: Matrix power requires a non-negative integer exponent.");
    EXPECT_EQ(errorText(interp, "v:5"), "Error: Range operands must be scalars (got 1x3).");
    EXPECT_EQ(errorText(interp, "x = 'hi'"),
              "Error: Strings are not supported at line 1, column 5.");
    EXPECT_EQ(errorText(interp, "x = 1 +"), "Error: Unexpected end of input at line 1, column 8.");
}

// ---- Error guarantees ------------------------------------------------------------------

TEST(ErrorGuarantees, AllErrorsAreMiniLabErrors) {
    EXPECT_THROW(parse("y = (1+]"), MiniLabError);
    try {
        parse("a = 1\nb = (2 *)");
        FAIL();
    } catch (const SyntaxError& e) {
        EXPECT_EQ(e.line(), 2);
        EXPECT_EQ(e.column(), 9);
    }
}

TEST(ErrorGuarantees, SessionSurvivesAndVariablesAreUnchanged) {
    Interpreter interp;
    interp.evaluate("A = [1 2; 3 4]; ans = 9;");
    const auto before = interp.variables();
    const char* failing[] = {"y = (1+]",          "xx",           "A = A + [1; 2; 3]",
                             "A = A * [1 2 3]",   "A(3, 1) = 5",  "A(1, :) = [1 2 3]",
                             "eye(1, 2, 3)",      "A = [1 2; 3]", "A(1) = undefinedName"};
    for (const char* source : failing) {
        const Result r = interp.evaluate(source);
        EXPECT_FALSE(r.ok) << source;
        const auto after = interp.variables();
        ASSERT_EQ(after.size(), before.size()) << source;
        for (std::size_t i = 0; i < after.size(); ++i) {
            EXPECT_EQ(after[i].name, before[i].name) << source;
            EXPECT_EQ(after[i].preview, before[i].preview) << source;
        }
    }
    EXPECT_TRUE(interp.evaluate("A(1, 1)").ok);  // still usable afterwards
}
