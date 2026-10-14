// Unit tests for every built-in in the registry, plus argument-count checks.
// Expected values are hand-computed or follow MATLAB's documented behavior.
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>

#include "TestSession.hpp"
#include "minilab/Builtins.hpp"
#include "minilab/Interpreter.hpp"

using namespace minilab;
using minilab::testing::expectNear;
using M = Matrix<double>;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

class BuiltinsTest : public ::testing::Test {
protected:
    M eval(const std::string& expr) { return session.eval(expr); }
    std::string errorOf(const std::string& source) { return session.errorOf(source); }

    minilab::testing::TestSession session;
};

}  // namespace

// ---- Construction --------------------------------------------------------------

TEST_F(BuiltinsTest, Zeros) {
    EXPECT_EQ(eval("zeros(2, 3)"), M(2, 3, 0.0));
    EXPECT_EQ(eval("zeros(2)"), M(2, 2, 0.0));
    EXPECT_EQ(eval("zeros([2 3])"), M(2, 3, 0.0));
    EXPECT_EQ(eval("zeros()"), M::scalar(0));
    EXPECT_EQ(eval("zeros(0, 3)").shapeString(), "0x3");
    EXPECT_EQ(eval("zeros(-1, 2)").shapeString(), "0x2");  // negative sizes mean 0
    EXPECT_EQ(errorOf("zeros(1.5)"), "Size inputs must be integers.");
    EXPECT_EQ(errorOf("zeros([1 2 3])"), "Size vector for 'zeros' must have two elements.");
}

TEST_F(BuiltinsTest, Ones) {
    EXPECT_EQ(eval("ones(2, 3)"), M(2, 3, 1.0));
    EXPECT_EQ(eval("ones(3)"), M(3, 3, 1.0));
    EXPECT_EQ(eval("ones"), M::scalar(1));
}

TEST_F(BuiltinsTest, Eye) {
    EXPECT_EQ(eval("eye(3)"), M::identity(3));
    EXPECT_EQ(eval("eye(2, 3)"), (M{{1, 0, 0}, {0, 1, 0}}));
    EXPECT_EQ(eval("eye(3, 2)"), (M{{1, 0}, {0, 1}, {0, 0}}));
}

TEST_F(BuiltinsTest, RandShapeAndRange) {
    const M r = eval("rand(3, 4)");
    EXPECT_EQ(r.shapeString(), "3x4");
    for (double v : r.data()) {
        EXPECT_GT(v, 0.0);
        EXPECT_LT(v, 1.0);
    }
    EXPECT_EQ(eval("rand").shapeString(), "1x1");
    EXPECT_EQ(eval("rand(2)").shapeString(), "2x2");
}

TEST_F(BuiltinsTest, RandIsReproducible) {
    // Every session starts from the same seed.
    minilab::testing::TestSession other;
    EXPECT_EQ(eval("rand(1, 5)"), other.eval("rand(1, 5)"));
    // rng(seed) restarts the sequence.
    auto seeded = [this](const std::string& seed, const std::string& call) {
        session.exec("rng(" + seed + ");");
        return eval(call);
    };
    const M first = seeded("42", "rand(2, 2)");
    EXPECT_EQ(first, seeded("42", "rand(2, 2)"));
    EXPECT_NE(first, seeded("43", "rand(2, 2)"));
    // Values fill in column-major order, so shape does not change the sequence.
    EXPECT_EQ(seeded("7", "rand(1, 3)"), seeded("7", "rand(3, 1)").transpose());
}

TEST_F(BuiltinsTest, RngValidatesSeed) {
    EXPECT_EQ(errorOf("rng(-1)"), "Seed must be a non-negative integer less than 2^32.");
    EXPECT_EQ(errorOf("rng(1.5)"), "Seed must be a non-negative integer less than 2^32.");
    EXPECT_EQ(errorOf("x = rng(1)"), "Too many output arguments for 'rng'.");
}

TEST_F(BuiltinsTest, Linspace) {
    EXPECT_EQ(eval("linspace(0, 1, 5)"), (M{{0, 0.25, 0.5, 0.75, 1}}));
    const M hundred = eval("linspace(1, 10)");
    EXPECT_EQ(hundred.cols(), 100u);
    EXPECT_EQ(hundred(0, 99), 10.0);
    EXPECT_EQ(eval("linspace(2, 5, 1)"), M::scalar(5));  // MATLAB returns the end point
    EXPECT_EQ(eval("linspace(0, 1, 0)").shapeString(), "1x0");
    EXPECT_EQ(eval("linspace(5, 1, 3)"), (M{{5, 3, 1}}));
}

// ---- Shape -------------------------------------------------------------------------

TEST_F(BuiltinsTest, Size) {
    session.exec("A = [1 2 3; 4 5 6];");
    EXPECT_EQ(eval("size(A)"), (M{{2, 3}}));
    EXPECT_EQ(eval("size(A, 1)"), M::scalar(2));
    EXPECT_EQ(eval("size(A, 2)"), M::scalar(3));
    EXPECT_EQ(eval("size(A, 3)"), M::scalar(1));
    EXPECT_EQ(eval("size([])"), (M{{0, 0}}));
    EXPECT_EQ(errorOf("size(A, 0)"), "Dimension argument must be a positive integer.");
}

TEST_F(BuiltinsTest, NumelAndLength) {
    EXPECT_EQ(eval("numel([1 2 3; 4 5 6])"), M::scalar(6));
    EXPECT_EQ(eval("numel([])"), M::scalar(0));
    EXPECT_EQ(eval("length([1 2 3; 4 5 6])"), M::scalar(3));
    EXPECT_EQ(eval("length(zeros(4, 1))"), M::scalar(4));
    EXPECT_EQ(eval("length([])"), M::scalar(0));
}

TEST_F(BuiltinsTest, ReshapeIsColumnMajor) {
    EXPECT_EQ(eval("reshape(1:6, 2, 3)"), (M{{1, 3, 5}, {2, 4, 6}}));
    EXPECT_EQ(eval("reshape(1:6, [3 2])"), (M{{1, 4}, {2, 5}, {3, 6}}));
    EXPECT_EQ(eval("reshape([1 2; 3 4], 1, 4)"), (M{{1, 3, 2, 4}}));
    EXPECT_EQ(errorOf("reshape(1:6, 4, 2)"),
              "Number of elements must not change (1x6 has 6, 4x2 needs 8).");
}

// ---- Linear algebra ----------------------------------------------------------------

TEST_F(BuiltinsTest, Det) {
    EXPECT_NEAR(eval("det([1 2; 3 4])")(0, 0), -2.0, 1e-12);
    EXPECT_EQ(eval("det([2 0; 0 3])"), M::scalar(6));
    EXPECT_EQ(eval("det([1 2; 2 4])"), M::scalar(0));
    EXPECT_EQ(eval("det([])"), M::scalar(1));
    EXPECT_EQ(errorOf("det([1 2 3])"), "Matrix must be square (1x3).");
}

TEST_F(BuiltinsTest, Inv) {
    expectNear(eval("inv([4 7; 2 6])"), M{{0.6, -0.7}, {-0.2, 0.4}});
    EXPECT_EQ(eval("inv([1 2; 2 4])"), M(2, 2, kInf));
    const auto warnings = session.evaluator.takeWarnings();
    ASSERT_EQ(warnings.size(), 1u);
    EXPECT_EQ(warnings[0], "Matrix is singular to working precision.");
    EXPECT_EQ(errorOf("inv([1 2 3])"), "Matrix must be square (1x3).");
}

TEST_F(BuiltinsTest, Trace) {
    EXPECT_EQ(eval("trace([1 2; 3 4])"), M::scalar(5));
    EXPECT_EQ(eval("trace(eye(7))"), M::scalar(7));
    EXPECT_EQ(errorOf("trace([1 2 3])"), "Matrix must be square (1x3).");
}

TEST_F(BuiltinsTest, Rank) {
    EXPECT_EQ(eval("rank([1 2; 3 4])"), M::scalar(2));
    EXPECT_EQ(eval("rank([1 2; 2 4])"), M::scalar(1));
    EXPECT_EQ(eval("rank([1 2 3; 4 5 6; 7 8 9])"), M::scalar(2));
    EXPECT_EQ(eval("rank(zeros(3))"), M::scalar(0));
}

TEST_F(BuiltinsTest, NormOfVectors) {
    EXPECT_EQ(eval("norm([3 4])"), M::scalar(5));
    EXPECT_EQ(eval("norm([3; 4])"), M::scalar(5));
    EXPECT_EQ(eval("norm([1 -2 3], 1)"), M::scalar(6));
    EXPECT_EQ(eval("norm([1 -2 3], Inf)"), M::scalar(3));
    EXPECT_NEAR(eval("norm([1 2 2], 3)")(0, 0), std::cbrt(17.0), 1e-12);
    EXPECT_EQ(eval("norm([])"), M::scalar(0));
}

TEST_F(BuiltinsTest, NormOfMatrices) {
    // 2-norm of [1 2; 3 4] is sqrt of the largest eigenvalue of [10 14; 14 20],
    // (30 + sqrt(884)) / 2.
    EXPECT_NEAR(eval("norm([1 2; 3 4])")(0, 0), std::sqrt((30 + std::sqrt(884.0)) / 2), 1e-12);
    EXPECT_NEAR(eval("norm(eye(3))")(0, 0), 1.0, 1e-12);
    EXPECT_NEAR(eval("norm([2 0 0; 0 -5 0; 0 0 3])")(0, 0), 5.0, 1e-12);
    EXPECT_EQ(eval("norm([1 2; 3 4], 1)"), M::scalar(6));    // largest column sum
    EXPECT_EQ(eval("norm([1 2; 3 4], Inf)"), M::scalar(7));  // largest row sum
    EXPECT_EQ(errorOf("norm([1 2; 3 4], 3)"), "Matrix norms support only p = 1, 2 and Inf.");
}

// ---- Reductions ----------------------------------------------------------------------

TEST_F(BuiltinsTest, Sum) {
    EXPECT_EQ(eval("sum([1 2; 3 4])"), (M{{4, 6}}));
    EXPECT_EQ(eval("sum([1 2 3])"), M::scalar(6));
    EXPECT_EQ(eval("sum([1; 2; 3])"), M::scalar(6));
    EXPECT_EQ(eval("sum([1 2; 3 4], 2)"), (M{{3}, {7}}));
    EXPECT_EQ(eval("sum([1 2; 3 4], 1)"), (M{{4, 6}}));
    EXPECT_EQ(eval("sum([])"), M::scalar(0));
    EXPECT_EQ(eval("sum(zeros(0, 3))"), M(1, 3, 0.0));
    EXPECT_EQ(errorOf("sum([1 2], 3)"), "Dimension argument must be 1 or 2.");
}

TEST_F(BuiltinsTest, Mean) {
    EXPECT_EQ(eval("mean([1 2; 3 4])"), (M{{2, 3}}));
    EXPECT_EQ(eval("mean([1 2 3 4])"), M::scalar(2.5));
    EXPECT_EQ(eval("mean([1 2; 3 4], 2)"), (M{{1.5}, {3.5}}));
    EXPECT_TRUE(std::isnan(eval("mean([])")(0, 0)));
}

TEST_F(BuiltinsTest, MaxAndMin) {
    EXPECT_EQ(eval("max([3 1 4; 1 5 9])"), (M{{3, 5, 9}}));
    EXPECT_EQ(eval("min([3 1 4; 1 5 9])"), (M{{1, 1, 4}}));
    EXPECT_EQ(eval("max([3 1 4])"), M::scalar(4));
    EXPECT_EQ(eval("min([3; 1; 4])"), M::scalar(1));
    EXPECT_EQ(eval("max([1 NaN 3])"), M::scalar(3));  // NaN is ignored
    EXPECT_EQ(eval("max([1 2; 3 4], 2)"), (M{{2, 2}, {3, 4}}));
    EXPECT_EQ(eval("min([1 5], [3 2])"), (M{{1, 2}}));
    EXPECT_TRUE(eval("max([])").isEmpty());
    EXPECT_EQ(errorOf("max([1 2], [1 2 3])"),
              "Arrays have incompatible sizes for this operation (1x2 max 1x3).");
}

// ---- Element-wise math -------------------------------------------------------------------

TEST_F(BuiltinsTest, ElementWiseMath) {
    EXPECT_EQ(eval("abs([-1 2 -3.5])"), (M{{1, 2, 3.5}}));
    EXPECT_EQ(eval("sqrt([4 9 16])"), (M{{2, 3, 4}}));
    EXPECT_TRUE(std::isnan(eval("sqrt(-1)")(0, 0)));  // MATLAB gives 0 + 1i; no complex here
    EXPECT_EQ(eval("exp(0)"), M::scalar(1));
    EXPECT_NEAR(eval("exp(1)")(0, 0), 2.718281828459045, 1e-15);
    EXPECT_EQ(eval("log(1)"), M::scalar(0));
    EXPECT_EQ(eval("log(0)"), M::scalar(-kInf));
    EXPECT_EQ(eval("sin(0)"), M::scalar(0));
    EXPECT_NEAR(eval("sin(pi / 2)")(0, 0), 1.0, 1e-15);
    EXPECT_EQ(eval("cos(0)"), M::scalar(1));
    EXPECT_NEAR(eval("cos(pi)")(0, 0), -1.0, 1e-15);
    EXPECT_EQ(eval("round([2.5 -2.5 1.4 -1.6])"), (M{{3, -3, 1, -2}}));  // half away from zero
    EXPECT_EQ(eval("abs([1 -2; -3 4])"), (M{{1, 2}, {3, 4}}));
}

// ---- Constants ---------------------------------------------------------------------------

TEST_F(BuiltinsTest, Constants) {
    EXPECT_EQ(eval("pi"), M::scalar(3.14159265358979323846));
    EXPECT_EQ(eval("e"), M::scalar(2.71828182845904523536));
    EXPECT_EQ(eval("Inf"), M::scalar(kInf));
    EXPECT_EQ(eval("-inf"), M::scalar(-kInf));
    EXPECT_TRUE(std::isnan(eval("NaN")(0, 0)));
    EXPECT_TRUE(std::isnan(eval("nan")(0, 0)));
    session.exec("e = 5;");  // a variable shadows the constant
    EXPECT_EQ(eval("e"), M::scalar(5));
}

// ---- Plotting and workspace ---------------------------------------------------------------

TEST(BuiltinsPlot, ProducesPlotData) {
    Interpreter interp;
    const Result r = interp.evaluate("x = 0:2; plot(x, x .^ 2)");
    ASSERT_TRUE(r.ok);
    ASSERT_TRUE(r.plot.has_value());
    EXPECT_EQ(r.plot->x, (std::vector<double>{0, 1, 2}));
    EXPECT_EQ(r.plot->y, (std::vector<double>{0, 1, 4}));
    EXPECT_TRUE(r.outputs.empty());
    for (const auto& v : interp.variables()) EXPECT_NE(v.name, "ans");  // plot sets no ans
}

TEST(BuiltinsPlot, SingleArgumentUsesIndices) {
    Interpreter interp;
    const Result r = interp.evaluate("plot([5 6 7])");
    ASSERT_TRUE(r.plot.has_value());
    EXPECT_EQ(r.plot->x, (std::vector<double>{1, 2, 3}));
}

TEST(BuiltinsPlot, Errors) {
    Interpreter interp;
    EXPECT_EQ(*interp.evaluate("plot(1:3, 1:4)").error, "Error: Vectors must be the same length.");
    EXPECT_EQ(*interp.evaluate("plot([1 2; 3 4])").error, "Error: plot expects vector inputs.");
    EXPECT_FALSE(interp.evaluate("1 + 1").plot.has_value());
}

TEST(BuiltinsWorkspace, ClearRemovesEverything) {
    Interpreter interp;
    interp.evaluate("a = 1; b = 2; 3;");
    ASSERT_EQ(interp.variables().size(), 3u);
    const Result r = interp.evaluate("clear");
    EXPECT_TRUE(r.ok);
    EXPECT_TRUE(r.outputs.empty());
    EXPECT_TRUE(interp.variables().empty());
}

TEST(BuiltinsWorkspace, WhoListsVariables) {
    Interpreter interp;
    EXPECT_TRUE(interp.evaluate("who").outputs.empty());
    interp.evaluate("b = 1; A = 2;");
    const Result r = interp.evaluate("who");
    ASSERT_EQ(r.outputs.size(), 1u);
    EXPECT_EQ(r.outputs[0].kind, "text");
    EXPECT_EQ(r.outputs[0].text, "Your variables are:\nA  b");
}

// ---- Argument counts ----------------------------------------------------------------------

// Calls every registered built-in with one argument too many and, where it
// needs arguments, one too few, and checks the registry's messages.
TEST(BuiltinsArgumentCounts, EveryBuiltin) {
    const char* names[] = {"zeros", "ones",  "eye",  "rand", "rng",   "linspace", "size",
                           "numel", "length", "reshape", "det", "inv", "trace", "rank",
                           "norm",  "sum",   "mean", "max",  "min",   "abs",      "sqrt",
                           "exp",   "log",   "sin",  "cos",  "round", "plot",     "clear",
                           "who",   "pi",    "e",    "Inf",  "inf",   "NaN",      "nan"};
    const BuiltinRegistry& registry = BuiltinRegistry::standard();
    EXPECT_EQ(registry.size(), std::size(names));

    auto callWith = [](const std::string& name, std::size_t count) {
        std::string source = name + "(";
        for (std::size_t i = 0; i < count; ++i) source += i == 0 ? "1" : ", 1";
        return source + ")";
    };
    for (const char* name : names) {
        const Builtin* builtin = registry.find(name);
        ASSERT_NE(builtin, nullptr) << name;
        Interpreter interp;
        EXPECT_EQ(interp.evaluate(callWith(name, builtin->maxArgs + 1)).error.value_or(""),
                  std::string("Error: Too many input arguments for '") + name + "'.")
            << name;
        if (builtin->minArgs > 0) {
            EXPECT_EQ(interp.evaluate(callWith(name, builtin->minArgs - 1)).error.value_or(""),
                      std::string("Error: Not enough input arguments for '") + name + "'.")
                << name;
        }
    }
}
