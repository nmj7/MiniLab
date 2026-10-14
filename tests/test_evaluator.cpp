// Unit tests for the Evaluator and the Interpreter facade: arithmetic,
// assignment, ans, semicolon suppression, transpose, ranges, matrix literals,
// display text, and the guarantee that a failing statement leaves the
// variable table unchanged.
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>

#include "minilab/Errors.hpp"
#include "minilab/Evaluator.hpp"
#include "minilab/Interpreter.hpp"
#include "minilab/Parser.hpp"

using namespace minilab;
using M = Matrix<double>;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

// Evaluator-level tests: run source, then inspect variables directly.
class EvaluatorTest : public ::testing::Test {
protected:
    // Executes every statement in `source`; returns the last display, if any.
    std::optional<Evaluator::Display> exec(const std::string& source) {
        const Program program = parse(source);
        std::optional<Evaluator::Display> last;
        for (const StmtPtr& stmt : program.statements) last = evaluator.execute(*stmt);
        return last;
    }

    M var(const std::string& name) {
        const Value* value = evaluator.environment().find(name);
        if (!value) {
            ADD_FAILURE() << "no variable named " << name;
            return M();
        }
        return value->matrix();
    }

    // The value of one expression.
    M eval(const std::string& expr) {
        exec(expr + ";");
        return var("ans");
    }

    Evaluator evaluator;
};

void expectNear(const M& actual, const M& expected, double tol = 1e-12) {
    ASSERT_EQ(actual.shapeString(), expected.shapeString());
    for (std::size_t i = 0; i < actual.rows(); ++i)
        for (std::size_t j = 0; j < actual.cols(); ++j)
            EXPECT_NEAR(actual(i, j), expected(i, j), tol) << "at (" << i << "," << j << ")";
}

// Every line of a Result as the CLI prints it.
std::string transcript(const Result& r) {
    std::string out;
    for (const auto& w : r.warnings) out += w + "\n";
    for (const auto& o : r.outputs) out += o.text + "\n";
    if (r.error) out += *r.error + "\n";
    return out;
}

}  // namespace

// ---- Arithmetic --------------------------------------------------------------

TEST_F(EvaluatorTest, ScalarArithmetic) {
    EXPECT_EQ(eval("2 + 3 * 4"), M::scalar(14));
    EXPECT_EQ(eval("-2^2"), M::scalar(-4));
    EXPECT_EQ(eval("2^3^2"), M::scalar(64));
    EXPECT_EQ(eval("7 - 10"), M::scalar(-3));
    EXPECT_EQ(eval("6 / 4"), M::scalar(1.5));
    EXPECT_EQ(eval("2 \\ 6"), M::scalar(3));
    EXPECT_EQ(eval("+5"), M::scalar(5));
    EXPECT_EQ(eval("1 / 0"), M::scalar(kInf));
}

TEST_F(EvaluatorTest, MatrixArithmetic) {
    exec("A = [1 2; 3 4];");
    EXPECT_EQ(eval("A + 1"), (M{{2, 3}, {4, 5}}));
    EXPECT_EQ(eval("10 - A"), (M{{9, 8}, {7, 6}}));
    EXPECT_EQ(eval("A * A"), (M{{7, 10}, {15, 22}}));
    EXPECT_EQ(eval("2 * A"), (M{{2, 4}, {6, 8}}));
    EXPECT_EQ(eval("A .* A"), (M{{1, 4}, {9, 16}}));
    EXPECT_EQ(eval("A ./ A"), (M{{1, 1}, {1, 1}}));
    EXPECT_EQ(eval("A .^ 2"), (M{{1, 4}, {9, 16}}));
    EXPECT_EQ(eval("2 .^ A"), (M{{2, 4}, {8, 16}}));
    EXPECT_EQ(eval("A / 2"), (M{{0.5, 1}, {1.5, 2}}));
    EXPECT_EQ(eval("-A"), (M{{-1, -2}, {-3, -4}}));
}

TEST_F(EvaluatorTest, MatrixPower) {
    exec("A = [1 1; 1 0];");
    EXPECT_EQ(eval("A ^ 10"), (M{{89, 55}, {55, 34}}));
    EXPECT_EQ(eval("A ^ 0"), M::identity(2));
    EXPECT_EQ(eval("A ^ 1"), (M{{1, 1}, {1, 0}}));
}

TEST_F(EvaluatorTest, MatrixPowerErrors) {
    EXPECT_THROW(exec("[1 2 3] ^ 2"), DimensionError);
    EXPECT_THROW(exec("2 ^ [1 2]"), DimensionError);
    EXPECT_THROW(exec("[1 2; 3 4] ^ 0.5"), MiniLabError);
    EXPECT_THROW(exec("[1 2; 3 4] ^ -1"), MiniLabError);
}

TEST_F(EvaluatorTest, LeftDivisionSolvesSystems) {
    exec("A = [1 2; 3 4]; b = [5; 6];");
    expectNear(eval("A \\ b"), M{{-4}, {4.5}});
    expectNear(eval("inv(A) * b"), M{{-4}, {4.5}});
}

TEST_F(EvaluatorTest, RightDivisionNeedsScalarDivisor) {
    try {
        exec("[1 2; 3 4] / [1 2; 3 4]");
        FAIL();
    } catch (const DimensionError& e) {
        EXPECT_STREQ(e.what(), "Right division requires a scalar divisor (2x2 / 2x2).");
    }
}

TEST_F(EvaluatorTest, DimensionErrorsPropagate) {
    EXPECT_THROW(exec("[1 2] + [1 2 3]"), DimensionError);
    EXPECT_THROW(exec("[1 2; 3 4] * [1 2 3]"), DimensionError);
}

// ---- Transpose ---------------------------------------------------------------

TEST_F(EvaluatorTest, Transpose) {
    EXPECT_EQ(eval("[1 2 3]'"), (M{{1}, {2}, {3}}));
    exec("A = [1 2; 3 4];");
    EXPECT_EQ(eval("A'"), (M{{1, 3}, {2, 4}}));
    EXPECT_EQ(eval("A''"), (M{{1, 2}, {3, 4}}));
    EXPECT_EQ(eval("A' * A"), (M{{10, 14}, {14, 20}}));
}

// ---- Ranges ------------------------------------------------------------------

TEST_F(EvaluatorTest, Ranges) {
    EXPECT_EQ(eval("1:5"), (M{{1, 2, 3, 4, 5}}));
    EXPECT_EQ(eval("5:-1:1"), (M{{5, 4, 3, 2, 1}}));
    EXPECT_EQ(eval("0:0.25:1"), (M{{0, 0.25, 0.5, 0.75, 1}}));
    EXPECT_EQ(eval("1:2:6"), (M{{1, 3, 5}}));
    EXPECT_EQ(eval("3:3"), M::scalar(3));
    EXPECT_EQ(eval("-1:1"), (M{{-1, 0, 1}}));
}

TEST_F(EvaluatorTest, EmptyRanges) {
    EXPECT_EQ(eval("1:0").shapeString(), "1x0");
    EXPECT_EQ(eval("1:-1:2").shapeString(), "1x0");
    EXPECT_EQ(eval("1:0:5").shapeString(), "1x0");
}

TEST_F(EvaluatorTest, DecimalRangeEndsExactly) {
    const M r = eval("0:0.1:1");
    ASSERT_EQ(r.cols(), 11u);
    EXPECT_EQ(r(0, 10), 1.0);
    EXPECT_NEAR(r(0, 3), 0.3, 1e-15);
}

TEST_F(EvaluatorTest, RangeOperandsMustBeScalars) {
    EXPECT_THROW(exec("[1 2]:5"), DimensionError);
}

// ---- Matrix literals -----------------------------------------------------------

TEST_F(EvaluatorTest, MatrixLiterals) {
    EXPECT_EQ(eval("[1 2; 3 4]"), (M{{1, 2}, {3, 4}}));
    EXPECT_EQ(eval("[1 -2]"), (M{{1, -2}}));
    EXPECT_EQ(eval("[1 - 2]"), M::scalar(-1));
    EXPECT_TRUE(eval("[]").isEmpty());
    EXPECT_EQ(eval("[1:3; 4:6]"), (M{{1, 2, 3}, {4, 5, 6}}));
}

TEST_F(EvaluatorTest, MatrixConcatenation) {
    exec("A = [1 2; 3 4];");
    EXPECT_EQ(eval("[A A]"), (M{{1, 2, 1, 2}, {3, 4, 3, 4}}));
    EXPECT_EQ(eval("[A; 5 6]"), (M{{1, 2}, {3, 4}, {5, 6}}));
    EXPECT_EQ(eval("[[1 2] 3]"), (M{{1, 2, 3}}));
    EXPECT_EQ(eval("[A, [], [9; 9]]"), (M{{1, 2, 9}, {3, 4, 9}}));
}

TEST_F(EvaluatorTest, InconsistentConcatenation) {
    try {
        exec("[1 2; 3]");
        FAIL();
    } catch (const DimensionError& e) {
        EXPECT_STREQ(e.what(), "Dimensions of arrays being concatenated are not consistent.");
    }
}

// ---- Names, assignment and ans --------------------------------------------------

TEST_F(EvaluatorTest, AssignmentStoresAndDisplays) {
    const auto shown = exec("x = 3 + 4");
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->name, "x");
    EXPECT_EQ(var("x"), M::scalar(7));
    EXPECT_FALSE(evaluator.environment().has("ans"));
}

TEST_F(EvaluatorTest, ExpressionSetsAns) {
    const auto shown = exec("1 + 1");
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->name, "ans");
    EXPECT_EQ(var("ans"), M::scalar(2));
    exec("ans * 10;");
    EXPECT_EQ(var("ans"), M::scalar(20));
}

TEST_F(EvaluatorTest, BareVariableDisplaysByNameWithoutTouchingAns) {
    exec("x = 5; 9;");
    const auto shown = exec("x");
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->name, "x");
    EXPECT_EQ(var("ans"), M::scalar(9));
}

TEST_F(EvaluatorTest, SemicolonSuppressesDisplay) {
    EXPECT_FALSE(exec("y = 2;").has_value());
    EXPECT_FALSE(exec("y + 1;").has_value());
    EXPECT_EQ(var("ans"), M::scalar(3));
}

TEST_F(EvaluatorTest, ReassignmentReplacesValue) {
    exec("a = 1; a = [1 2 3];");
    EXPECT_EQ(var("a"), (M{{1, 2, 3}}));
    exec("a = a * 2;");
    EXPECT_EQ(var("a"), (M{{2, 4, 6}}));
}

TEST_F(EvaluatorTest, UndefinedName) {
    try {
        exec("xx + 1");
        FAIL();
    } catch (const UndefinedNameError& e) {
        EXPECT_STREQ(e.what(), "Unrecognized function or variable 'xx'.");
    }
    EXPECT_THROW(exec("nosuchfn(1)"), UndefinedNameError);
}

// ---- Failure guard ----------------------------------------------------------------

TEST_F(EvaluatorTest, FailingStatementLeavesEnvironmentUnchanged) {
    exec("x = 1; ans = 7;");
    EXPECT_THROW(exec("x = [1 2] + [1 2 3]"), DimensionError);
    EXPECT_EQ(var("x"), M::scalar(1));
    EXPECT_THROW(exec("[1 2] * [3 4]"), DimensionError);
    EXPECT_EQ(var("ans"), M::scalar(7));
    EXPECT_THROW(exec("z = undefinedThing"), UndefinedNameError);
    EXPECT_FALSE(evaluator.environment().has("z"));
    EXPECT_EQ(evaluator.environment().variables().size(), 2u);
}

// ---- Built-in calls (registry wiring; the full set is Milestone 4) -----------------

TEST_F(EvaluatorTest, InvBuiltin) {
    expectNear(eval("inv([1 2; 3 4])"), M{{-2, 1}, {1.5, -0.5}});
    EXPECT_TRUE(evaluator.takeWarnings().empty());
}

TEST_F(EvaluatorTest, InvSingularWarnsAndReturnsInf) {
    EXPECT_EQ(eval("inv([1 2; 2 4])"), M(2, 2, kInf));
    const auto warnings = evaluator.takeWarnings();
    ASSERT_EQ(warnings.size(), 1u);
    EXPECT_EQ(warnings[0], "Matrix is singular to working precision.");
}

TEST_F(EvaluatorTest, BuiltinArgumentCounts) {
    try {
        exec("inv(1, 2)");
        FAIL();
    } catch (const ArgumentError& e) {
        EXPECT_STREQ(e.what(), "Too many input arguments for 'inv'.");
    }
    try {
        exec("inv()");
        FAIL();
    } catch (const ArgumentError& e) {
        EXPECT_STREQ(e.what(), "Not enough input arguments for 'inv'.");
    }
    EXPECT_THROW(exec("inv"), ArgumentError);  // bare name calls with zero args
}

TEST_F(EvaluatorTest, VariableShadowsBuiltinName) {
    exec("inv = 3;");
    EXPECT_EQ(eval("inv + 1"), M::scalar(4));
}

// ---- Interpreter facade -------------------------------------------------------------

TEST(Interpreter, SpecSessionDisplayText) {
    Interpreter interp;
    EXPECT_EQ(transcript(interp.evaluate("A = [1 2; 3 4]")), "A =\n     1     2\n     3     4\n");
    EXPECT_EQ(transcript(interp.evaluate("B = A' * A;")), "");
    EXPECT_EQ(transcript(interp.evaluate("x = inv(A) * [5; 6]")),
              "x =\n   -4.0000\n    4.5000\n");
    EXPECT_EQ(transcript(interp.evaluate("A .* A")), "ans =\n     1     4\n     9    16\n");
    EXPECT_EQ(transcript(interp.evaluate("v = 1:5")),
              "v =\n     1     2     3     4     5\n");
    const Result r = interp.evaluate("A * [1 2 3]");
    EXPECT_FALSE(r.ok);
    EXPECT_EQ(*r.error,
              "Error: Incorrect dimensions for matrix multiplication. Inner dimensions must "
              "agree (2x2 * 1x3).");
}

TEST(Interpreter, SeveralStatementsOnOneLine) {
    Interpreter interp;
    const Result r = interp.evaluate("a = 1, b = 2; c = 3");
    ASSERT_TRUE(r.ok);
    ASSERT_EQ(r.outputs.size(), 2u);
    EXPECT_EQ(r.outputs[0].name, "a");
    EXPECT_EQ(r.outputs[0].kind, "value");
    EXPECT_EQ(r.outputs[1].name, "c");
}

TEST(Interpreter, StopsAtFirstErrorAndKeepsEarlierEffects) {
    Interpreter interp;
    const Result r = interp.evaluate("a = 1\nb = q\nc = 3");
    EXPECT_FALSE(r.ok);
    ASSERT_EQ(r.outputs.size(), 1u);
    EXPECT_EQ(*r.error, "Error: Unrecognized function or variable 'q'.");
    const auto vars = interp.variables();
    ASSERT_EQ(vars.size(), 1u);
    EXPECT_EQ(vars[0].name, "a");
}

TEST(Interpreter, SyntaxErrorRunsNothing) {
    Interpreter interp;
    const Result r = interp.evaluate("a = 1; y = (1+]");
    EXPECT_FALSE(r.ok);
    EXPECT_EQ(*r.error, "Error: Unexpected ']' at line 1, column 15.");
    EXPECT_TRUE(interp.variables().empty());
}

TEST(Interpreter, WarningsAreReported) {
    Interpreter interp;
    const Result r = interp.evaluate("inv([0 0; 0 0])");
    EXPECT_TRUE(r.ok);
    ASSERT_EQ(r.warnings.size(), 1u);
    EXPECT_EQ(r.warnings[0], "Warning: Matrix is singular to working precision.");
    EXPECT_EQ(r.outputs[0].text, "ans =\n   Inf   Inf\n   Inf   Inf");
}

TEST(Interpreter, SingularLeftDivisionWarns) {
    Interpreter interp;
    const Result r = interp.evaluate("[1 1; 1 1] \\ [1; 2]");
    EXPECT_TRUE(r.ok);
    ASSERT_EQ(r.warnings.size(), 1u);
}

TEST(Interpreter, VariablesAndClear) {
    Interpreter interp;
    interp.evaluate("b = [1 2; 3 4]; a = 5; 1:3;");
    const auto vars = interp.variables();
    ASSERT_EQ(vars.size(), 3u);
    EXPECT_EQ(vars[0].name, "a");  // sorted by name
    EXPECT_EQ(vars[0].preview, "5");
    EXPECT_EQ(vars[1].name, "ans");
    EXPECT_EQ(vars[1].rows, 1u);
    EXPECT_EQ(vars[1].cols, 3u);
    EXPECT_EQ(vars[2].name, "b");
    EXPECT_EQ(vars[2].preview, "[1 2; 3 4]");
    interp.clear();
    EXPECT_TRUE(interp.variables().empty());
}

TEST(Interpreter, EmptyInputIsOk) {
    Interpreter interp;
    const Result r = interp.evaluate("");
    EXPECT_TRUE(r.ok);
    EXPECT_TRUE(r.outputs.empty());
    EXPECT_FALSE(r.error.has_value());
}

// ---- Indexing (Milestone 4) ------------------------------------------------------------

TEST_F(EvaluatorTest, IndexSingleElement) {
    exec("A = [1 2; 3 4];");
    EXPECT_EQ(eval("A(2, 1)"), M::scalar(3));
    EXPECT_EQ(eval("A(1, 2)"), M::scalar(2));
}

TEST_F(EvaluatorTest, LinearIndexIsColumnMajor) {
    exec("A = [1 2; 3 4];");
    EXPECT_EQ(eval("A(2)"), M::scalar(3));
    EXPECT_EQ(eval("A(3)"), M::scalar(2));
    EXPECT_EQ(eval("A(:)"), (M{{1}, {3}, {2}, {4}}));
}

TEST_F(EvaluatorTest, ColonSelectsRowsAndColumns) {
    exec("A = [1 2 3; 4 5 6];");
    EXPECT_EQ(eval("A(2, :)"), (M{{4, 5, 6}}));
    EXPECT_EQ(eval("A(:, 1)"), (M{{1}, {4}}));
    EXPECT_EQ(eval("A(:, :)"), (M{{1, 2, 3}, {4, 5, 6}}));
    EXPECT_EQ(eval("A()"), (M{{1, 2, 3}, {4, 5, 6}}));
}

TEST_F(EvaluatorTest, VectorAndRangeIndices) {
    exec("A = [1 2 3; 4 5 6]; v = 10:10:50; c = v';");
    EXPECT_EQ(eval("A([1 2], 2)"), (M{{2}, {5}}));
    EXPECT_EQ(eval("A(2, 2:3)"), (M{{5, 6}}));
    EXPECT_EQ(eval("v([1 3 5])"), (M{{10, 30, 50}}));
    EXPECT_EQ(eval("v(2:4)"), (M{{20, 30, 40}}));
    EXPECT_EQ(eval("c([1 2])"), (M{{10}, {20}}));   // a column keeps its orientation
    EXPECT_EQ(eval("A([1 2 3])"), (M{{1, 4, 2}}));  // a matrix takes the index's shape
    EXPECT_EQ(eval("A([1; 2])"), (M{{1}, {4}}));
    EXPECT_EQ(eval("v([3 3])"), (M{{30, 30}}));
}

TEST_F(EvaluatorTest, IndexIntoScalar) {
    exec("x = 5;");
    EXPECT_EQ(eval("x(1)"), M::scalar(5));
    EXPECT_EQ(eval("x(1, 1)"), M::scalar(5));
    EXPECT_EQ(eval("x([1 1 1])"), (M{{5, 5, 5}}));
}

TEST_F(EvaluatorTest, IndexErrors) {
    exec("A = [1 2; 3 4];");
    try {
        exec("A(3, 1)");
        FAIL();
    } catch (const IndexError& e) {
        EXPECT_STREQ(e.what(), "Index (3,1) exceeds matrix dimensions (2x2).");
    }
    EXPECT_THROW(exec("A(1, 3)"), IndexError);
    EXPECT_THROW(exec("A(5)"), IndexError);
    EXPECT_THROW(exec("A(0)"), IndexError);
    EXPECT_THROW(exec("A(-1)"), IndexError);
    EXPECT_THROW(exec("A(1.5)"), IndexError);
    EXPECT_THROW(exec("A(1, 1, 1)"), IndexError);
}

TEST_F(EvaluatorTest, VariableNamedLikeBuiltinIsIndexed) {
    exec("sum = [4 5 6];");
    EXPECT_EQ(eval("sum(2)"), M::scalar(5));
}

// ---- Index assignment ------------------------------------------------------------------

TEST_F(EvaluatorTest, AssignElement) {
    exec("A = [1 2; 3 4];");
    const auto shown = exec("A(1, 2) = 9");
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->name, "A");
    EXPECT_EQ(shown->value.matrix(), (M{{1, 9}, {3, 4}}));
    EXPECT_EQ(var("A"), (M{{1, 9}, {3, 4}}));
    EXPECT_FALSE(evaluator.environment().has("ans"));
}

TEST_F(EvaluatorTest, AssignRowsColumnsAndLinear) {
    exec("A = zeros(2, 3);");
    exec("A(2, :) = [7 8 9];");
    EXPECT_EQ(var("A"), (M{{0, 0, 0}, {7, 8, 9}}));
    exec("A(:, 1) = 5;");  // scalar fills the selection
    EXPECT_EQ(var("A"), (M{{5, 0, 0}, {5, 8, 9}}));
    exec("A(4) = -1;");    // column-major position 4 is (2, 2)
    EXPECT_EQ(var("A"), (M{{5, 0, 0}, {5, -1, 9}}));
    exec("A(:) = 1:6;");   // fills in column-major order
    EXPECT_EQ(var("A"), (M{{1, 3, 5}, {2, 4, 6}}));
    exec("A([1 2], [1 3]) = [10 30; 20 40];");
    EXPECT_EQ(var("A"), (M{{10, 3, 30}, {20, 4, 40}}));
}

TEST_F(EvaluatorTest, AssignVectorElements) {
    exec("v = 1:5; v([1 3]) = [100 300];");
    EXPECT_EQ(var("v"), (M{{100, 2, 300, 4, 5}}));
}

TEST_F(EvaluatorTest, AssignSuppressed) {
    exec("A = [1 2];");
    EXPECT_FALSE(exec("A(1) = 3;").has_value());
    EXPECT_EQ(var("A"), (M{{3, 2}}));
}

TEST_F(EvaluatorTest, AssignErrorsLeaveMatrixUnchanged) {
    exec("A = [1 2; 3 4];");
    EXPECT_THROW(exec("A(3, 1) = 5"), IndexError);  // growing is not supported
    EXPECT_THROW(exec("A(1, :) = [1 2 3]"), DimensionError);
    EXPECT_THROW(exec("A(0) = 1"), IndexError);
    EXPECT_THROW(exec("A(1) = nothing"), UndefinedNameError);
    EXPECT_EQ(var("A"), (M{{1, 2}, {3, 4}}));
    EXPECT_THROW(exec("B(1) = 1"), UndefinedNameError);
    EXPECT_FALSE(evaluator.environment().has("B"));
}
