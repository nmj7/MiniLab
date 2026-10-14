// Unit tests for the Matrix<T> engine: construction, access, arithmetic,
// transpose, Gaussian-elimination routines, and every dimension error.
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>

#include "minilab/Matrix.hpp"

using minilab::DimensionError;
using minilab::IndexError;
using minilab::SingularMatrixError;
using M = minilab::Matrix<double>;
using MI = minilab::Matrix<int>;

namespace {

// Asserts two matrices have the same shape and agree element-wise within tol.
void expectNear(const M& actual, const M& expected, double tol = 1e-9) {
    ASSERT_EQ(actual.rows(), expected.rows());
    ASSERT_EQ(actual.cols(), expected.cols());
    for (std::size_t i = 0; i < actual.rows(); ++i) {
        for (std::size_t j = 0; j < actual.cols(); ++j) {
            EXPECT_NEAR(actual(i, j), expected(i, j), tol) << "at (" << i << "," << j << ")";
        }
    }
}

// Runs `fn` and checks it throws exactly ErrorT with exactly `message`.
template <typename ErrorT, typename Fn>
void expectError(Fn fn, const std::string& message) {
    try {
        fn();
        FAIL() << "expected an exception with message: " << message;
    } catch (const ErrorT& e) {
        EXPECT_EQ(std::string(e.what()), message);
    }
}

}  // namespace

// ---- Construction and shape ------------------------------------------------

TEST(MatrixConstruct, DefaultIsEmpty) {
    M m;
    EXPECT_EQ(m.rows(), 0u);
    EXPECT_EQ(m.cols(), 0u);
    EXPECT_TRUE(m.isEmpty());
    EXPECT_EQ(m.shapeString(), "0x0");
}

TEST(MatrixConstruct, FillConstructor) {
    M m(2, 3, 7.5);
    EXPECT_EQ(m.rows(), 2u);
    EXPECT_EQ(m.cols(), 3u);
    EXPECT_EQ(m.numel(), 6u);
    for (double v : m.data()) EXPECT_EQ(v, 7.5);
}

TEST(MatrixConstruct, InitializerListIsRowMajor) {
    M m{{1, 2, 3}, {4, 5, 6}};
    EXPECT_EQ(m.shapeString(), "2x3");
    EXPECT_EQ(m(0, 2), 3);
    EXPECT_EQ(m(1, 0), 4);
    EXPECT_EQ(m.data(), (std::vector<double>{1, 2, 3, 4, 5, 6}));
}

TEST(MatrixConstruct, RaggedRowsThrow) {
    expectError<DimensionError>([] { M m{{1, 2}, {3}}; },
                                "Dimensions of arrays being concatenated are not consistent.");
}

TEST(MatrixConstruct, IdentityAndScalar) {
    EXPECT_EQ(M::identity(3), (M{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}));
    EXPECT_TRUE(M::identity(0).isEmpty());
    M s = M::scalar(4);
    EXPECT_TRUE(s.isScalar());
    EXPECT_EQ(s(0, 0), 4);
}

TEST(MatrixConstruct, ShapePredicates) {
    EXPECT_TRUE((M{{1, 2}, {3, 4}}).isSquare());
    EXPECT_FALSE((M{{1, 2, 3}}).isSquare());
    EXPECT_FALSE((M{{1, 2, 3}}).isScalar());
}

// ---- Element access ----------------------------------------------------------

TEST(MatrixAccess, ReadAndWrite) {
    M m(2, 2);
    m(1, 0) = 9;
    EXPECT_EQ(m(1, 0), 9);
    EXPECT_EQ(m(0, 0), 0);
}

TEST(MatrixAccess, OutOfRangeReportsOneBasedIndex) {
    M m{{1, 2}, {3, 4}};
    expectError<IndexError>([&] { (void)m(2, 0); },
                            "Index (3,1) exceeds matrix dimensions (2x2).");
    expectError<IndexError>([&] { (void)m(0, 5); },
                            "Index (1,6) exceeds matrix dimensions (2x2).");
    const M& cm = m;
    EXPECT_THROW((void)cm(2, 2), IndexError);
}

TEST(MatrixAccess, Equality) {
    EXPECT_EQ((M{{1, 2}}), (M{{1, 2}}));
    EXPECT_NE((M{{1, 2}}), (M{{1}, {2}}));
    EXPECT_NE((M{{1, 2}}), (M{{1, 3}}));
}

// ---- Arithmetic --------------------------------------------------------------

TEST(MatrixArithmetic, AddAndSubtract) {
    M a{{1, 2}, {3, 4}};
    M b{{10, 20}, {30, 40}};
    EXPECT_EQ(a + b, (M{{11, 22}, {33, 44}}));
    EXPECT_EQ(b - a, (M{{9, 18}, {27, 36}}));
}

TEST(MatrixArithmetic, OneByOneOperandBroadcasts) {
    M a{{1, 2}, {3, 4}};
    EXPECT_EQ(a + M::scalar(1), (M{{2, 3}, {4, 5}}));
    EXPECT_EQ(M::scalar(10) - a, (M{{9, 8}, {7, 6}}));
    EXPECT_EQ(M::scalar(2) * a, (M{{2, 4}, {6, 8}}));
    EXPECT_EQ(a * M::scalar(3), (M{{3, 6}, {9, 12}}));
}

TEST(MatrixArithmetic, ScalarOverloads) {
    M a{{1, 2}, {3, 4}};
    EXPECT_EQ(a + 1.0, (M{{2, 3}, {4, 5}}));
    EXPECT_EQ(1.0 + a, (M{{2, 3}, {4, 5}}));
    EXPECT_EQ(a - 1.0, (M{{0, 1}, {2, 3}}));
    EXPECT_EQ(10.0 - a, (M{{9, 8}, {7, 6}}));
    EXPECT_EQ(a * 2.0, (M{{2, 4}, {6, 8}}));
    EXPECT_EQ(2.0 * a, (M{{2, 4}, {6, 8}}));
    EXPECT_EQ(a / 2.0, (M{{0.5, 1}, {1.5, 2}}));
}

TEST(MatrixArithmetic, UnaryMinus) {
    EXPECT_EQ(-(M{{1, -2}, {0, 4}}), (M{{-1, 2}, {-0.0, -4}}));
}

TEST(MatrixArithmetic, MatrixMultiply) {
    M a{{1, 2}, {3, 4}};
    M b{{5}, {6}};
    EXPECT_EQ(a * b, (M{{17}, {39}}));
    M c{{1, 2, 3}};  // 1x3 * 3x1 -> 1x1, 3x1 * 1x3 -> 3x3
    EXPECT_EQ(c * c.transpose(), (M{{14}}));
    EXPECT_EQ(c.transpose() * c, (M{{1, 2, 3}, {2, 4, 6}, {3, 6, 9}}));
}

TEST(MatrixArithmetic, MultiplyWithEmptyInnerDimensionGivesZeros) {
    M a(2, 0);
    M b(0, 3);
    EXPECT_EQ(a * b, M(2, 3, 0.0));  // MATLAB: zeros(2,0)*zeros(0,3) is zeros(2,3)
}

TEST(MatrixArithmetic, NaiveAndCacheFriendlyMultiplyAgree) {
    M a(7, 5);
    M b(5, 9);
    for (std::size_t i = 0; i < 7; ++i)
        for (std::size_t j = 0; j < 5; ++j) a(i, j) = std::sin(double(i * 5 + j));
    for (std::size_t i = 0; i < 5; ++i)
        for (std::size_t j = 0; j < 9; ++j) b(i, j) = std::cos(double(i * 9 + j));
    expectNear(a.multiply(b), a.multiplyNaive(b), 1e-12);
}

TEST(MatrixArithmetic, ElementWiseOps) {
    M a{{1, 2}, {3, 4}};
    M b{{2, 2}, {2, 0.5}};
    EXPECT_EQ(a.elementMul(a), (M{{1, 4}, {9, 16}}));
    EXPECT_EQ(a.elementDiv(b), (M{{0.5, 1}, {1.5, 8}}));
    EXPECT_EQ(a.elementPow(b), (M{{1, 4}, {9, 2}}));
}

TEST(MatrixArithmetic, ElementWiseBroadcastScalar) {
    M a{{1, 2}, {3, 4}};
    EXPECT_EQ(a.elementPow(M::scalar(2)), (M{{1, 4}, {9, 16}}));
    EXPECT_EQ(M::scalar(2).elementPow(a), (M{{2, 4}, {8, 16}}));
    EXPECT_EQ(M::scalar(12).elementDiv(a), (M{{12, 6}, {4, 3}}));
    EXPECT_EQ(a.elementMul(M::scalar(-1)), -a);
}

TEST(MatrixArithmetic, DivisionByZeroFollowsIeee) {
    M r = (M{{1, -1, 0}}).elementDiv(M::scalar(0));
    EXPECT_EQ(r(0, 0), std::numeric_limits<double>::infinity());
    EXPECT_EQ(r(0, 1), -std::numeric_limits<double>::infinity());
    EXPECT_TRUE(std::isnan(r(0, 2)));
}

// ---- Transpose ---------------------------------------------------------------

TEST(MatrixTranspose, Rectangular) {
    M a{{1, 2, 3}, {4, 5, 6}};
    EXPECT_EQ(a.transpose(), (M{{1, 4}, {2, 5}, {3, 6}}));
    EXPECT_EQ(a.transpose().transpose(), a);
}

TEST(MatrixTranspose, VectorsAndEmpty) {
    EXPECT_EQ((M{{1, 2, 3}}).transpose(), (M{{1}, {2}, {3}}));
    EXPECT_EQ(M(0, 3).transpose().shapeString(), "3x0");
}

// ---- Determinant -------------------------------------------------------------

TEST(MatrixDeterminant, HandComputedValues) {
    EXPECT_NEAR((M{{1, 2}, {3, 4}}).determinant(), -2.0, 1e-12);
    EXPECT_NEAR((M{{7}}).determinant(), 7.0, 1e-12);
    // 2*(0*1 - 4*(-1)) - (-3)*(1*1 - 4*5) + 1*(1*(-1) - 0*5) = 8 - 57 - 1 = -50
    EXPECT_NEAR((M{{2, -3, 1}, {1, 0, 4}, {5, -1, 1}}).determinant(), -50.0, 1e-9);
    EXPECT_NEAR(M::identity(5).determinant(), 1.0, 1e-12);
}

TEST(MatrixDeterminant, RowSwapFlipsSign) {
    EXPECT_NEAR((M{{0, 1}, {1, 0}}).determinant(), -1.0, 1e-12);
    EXPECT_NEAR((M{{0, 2, 0}, {0, 0, 3}, {4, 0, 0}}).determinant(), 24.0, 1e-12);
}

TEST(MatrixDeterminant, SingularIsZero) {
    EXPECT_EQ((M{{1, 2}, {2, 4}}).determinant(), 0.0);
    EXPECT_EQ((M{{0, 0}, {0, 0}}).determinant(), 0.0);
}

TEST(MatrixDeterminant, EmptyIsOne) {
    EXPECT_EQ(M().determinant(), 1.0);  // MATLAB: det([]) is 1
}

// ---- Inverse -----------------------------------------------------------------

TEST(MatrixInverse, KnownTwoByTwo) {
    expectNear((M{{1, 2}, {3, 4}}).inverse(), M{{-2, 1}, {1.5, -0.5}});
}

TEST(MatrixInverse, TimesOriginalIsIdentity) {
    const M cases[] = {
        M{{4, 7}, {2, 6}},
        M{{0, 1, 2}, {1, 0, 3}, {4, -3, 8}},  // needs a pivot swap at step one
        M{{2, -1, 0, 0}, {-1, 2, -1, 0}, {0, -1, 2, -1}, {0, 0, -1, 2}},
        M{{1e-3, 1}, {1, 1}},                 // small leading pivot
    };
    for (const M& a : cases) {
        const M inv = a.inverse();
        expectNear(a * inv, M::identity(a.rows()));
        expectNear(inv * a, M::identity(a.rows()));
    }
}

TEST(MatrixInverse, SingularReportsInsteadOfDividing) {
    expectError<SingularMatrixError>([] { (void)(M{{1, 2}, {2, 4}}).inverse(); },
                                     "Matrix is singular to working precision.");
    EXPECT_THROW((void)(M{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}).inverse(), SingularMatrixError);
    EXPECT_THROW((void)M(3, 3).inverse(), SingularMatrixError);
}

TEST(MatrixInverse, EmptyIsEmpty) {
    EXPECT_TRUE(M().inverse().isEmpty());
}

// ---- Solve -------------------------------------------------------------------

TEST(MatrixSolve, MatchesSpecExample) {
    // From the spec session: x = inv(A) * [5; 6] gives [-4; 4.5].
    M a{{1, 2}, {3, 4}};
    expectNear(a.solve(M{{5}, {6}}), M{{-4}, {4.5}});
    expectNear(a.inverse() * M{{5}, {6}}, M{{-4}, {4.5}});
}

TEST(MatrixSolve, ThreeByThreeWithPivoting) {
    M a{{0, 2, 1}, {1, -2, -3}, {-1, 1, 2}};
    M x{{1}, {2}, {3}};
    expectNear(a.solve(a * x), x);
}

TEST(MatrixSolve, MultipleRightHandSides) {
    M a{{3, 1}, {1, 2}};
    M x{{1, -2}, {4, 0.5}};
    expectNear(a.solve(a * x), x);
}

TEST(MatrixSolve, SingularThrows) {
    EXPECT_THROW((void)(M{{1, 1}, {1, 1}}).solve(M{{1}, {2}}), SingularMatrixError);
}

// ---- Rank --------------------------------------------------------------------

TEST(MatrixRank, Values) {
    EXPECT_EQ((M{{1, 2}, {3, 4}}).rank(), 2u);
    EXPECT_EQ((M{{1, 2}, {2, 4}}).rank(), 1u);
    EXPECT_EQ((M{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}).rank(), 2u);  // rows are linearly dependent
    EXPECT_EQ((M{{1, 2, 3}, {2, 4, 6}}).rank(), 1u);
    EXPECT_EQ((M{{1, 0}, {0, 1}, {1, 1}}).rank(), 2u);
    EXPECT_EQ((M{{0, 1, 0}, {0, 0, 1}}).rank(), 2u);  // pivot not in first column
    EXPECT_EQ(M(3, 4).rank(), 0u);
    EXPECT_EQ(M().rank(), 0u);
    EXPECT_EQ(M::identity(6).rank(), 6u);
}

// ---- Dimension errors --------------------------------------------------------

TEST(MatrixDimensionErrors, AddSubtract) {
    M a(2, 2, 1.0);
    M b(3, 1, 1.0);
    expectError<DimensionError>([&] { (void)(a + b); },
                                "Arrays have incompatible sizes for this operation (2x2 + 3x1).");
    expectError<DimensionError>([&] { (void)(a - b); },
                                "Arrays have incompatible sizes for this operation (2x2 - 3x1).");
}

TEST(MatrixDimensionErrors, ElementWise) {
    M a(2, 2, 1.0);
    M b(1, 3, 1.0);
    expectError<DimensionError>([&] { (void)a.elementMul(b); },
                                "Arrays have incompatible sizes for this operation (2x2 .* 1x3).");
    expectError<DimensionError>([&] { (void)a.elementDiv(b); },
                                "Arrays have incompatible sizes for this operation (2x2 ./ 1x3).");
    expectError<DimensionError>([&] { (void)a.elementPow(b); },
                                "Arrays have incompatible sizes for this operation (2x2 .^ 1x3).");
}

TEST(MatrixDimensionErrors, EmptyIsNotAScalar) {
    expectError<DimensionError>([] { (void)(M(2, 2) + M()); },
                                "Arrays have incompatible sizes for this operation (2x2 + 0x0).");
}

TEST(MatrixDimensionErrors, Multiply) {
    M a(2, 2, 1.0);
    M b(1, 3, 1.0);
    const std::string msg =
        "Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).";
    expectError<DimensionError>([&] { (void)(a * b); }, msg);
    expectError<DimensionError>([&] { (void)a.multiply(b); }, msg);
    expectError<DimensionError>([&] { (void)a.multiplyNaive(b); }, msg);
}

TEST(MatrixDimensionErrors, NonSquare) {
    M a(2, 3, 1.0);
    const std::string msg = "Matrix must be square (2x3).";
    expectError<DimensionError>([&] { (void)a.determinant(); }, msg);
    expectError<DimensionError>([&] { (void)a.inverse(); }, msg);
    expectError<DimensionError>([&] { (void)a.solve(M(2, 1)); }, msg);
}

TEST(MatrixDimensionErrors, SolveRowMismatch) {
    expectError<DimensionError>([] { (void)M::identity(2).solve(M(3, 1)); },
                                "Matrix dimensions must agree (2x2 \\ 3x1).");
}

TEST(MatrixDimensionErrors, AreMiniLabErrors) {
    EXPECT_THROW((void)(M(1, 2) + M(2, 1)), minilab::MiniLabError);
}

// ---- Matrix<int> ---------------------------------------------------------------

TEST(MatrixInt, ArithmeticIsExact) {
    MI a{{1, 2}, {3, 4}};
    EXPECT_EQ(a + a, (MI{{2, 4}, {6, 8}}));
    EXPECT_EQ(a - 1, (MI{{0, 1}, {2, 3}}));
    EXPECT_EQ(a * a, (MI{{7, 10}, {15, 22}}));
    EXPECT_EQ(a.multiplyNaive(a), a * a);
    EXPECT_EQ(a.elementMul(a), (MI{{1, 4}, {9, 16}}));
    EXPECT_EQ(a.elementPow(MI::scalar(2)), (MI{{1, 4}, {9, 16}}));
    EXPECT_EQ(-a, (MI{{-1, -2}, {-3, -4}}));
    EXPECT_EQ(a.transpose(), (MI{{1, 3}, {2, 4}}));
}

TEST(MatrixInt, DimensionErrorsMatchDouble) {
    expectError<DimensionError>([] { (void)(MI(2, 2) * MI(1, 3)); },
                                "Incorrect dimensions for matrix multiplication. Inner dimensions must agree (2x2 * 1x3).");
}

// ---- Concatenation and power ---------------------------------------------------

TEST(MatrixConcat, Horizontal) {
    EXPECT_EQ(M::horzcat({M{{1}, {2}}, M{{3, 4}, {5, 6}}}), (M{{1, 3, 4}, {2, 5, 6}}));
    EXPECT_EQ(M::horzcat({M(), M{{7}}}), (M{{7}}));  // empties are skipped
    EXPECT_TRUE(M::horzcat({}).isEmpty());
}

TEST(MatrixConcat, Vertical) {
    EXPECT_EQ(M::vertcat({M{{1, 2}}, M{{3, 4}, {5, 6}}}), (M{{1, 2}, {3, 4}, {5, 6}}));
    EXPECT_EQ(M::vertcat({M{{1, 2}}, M(1, 0)}), (M{{1, 2}}));
}

TEST(MatrixConcat, InconsistentShapesThrow) {
    const std::string msg = "Dimensions of arrays being concatenated are not consistent.";
    expectError<DimensionError>([] { (void)M::horzcat({M(2, 1), M(3, 1)}); }, msg);
    expectError<DimensionError>([] { (void)M::vertcat({M(1, 2), M(1, 3)}); }, msg);
}

TEST(MatrixPower, IntegerPowers) {
    M a{{1, 1}, {1, 0}};
    EXPECT_EQ(a.power(0), M::identity(2));
    EXPECT_EQ(a.power(1), a);
    EXPECT_EQ(a.power(5), a * a * a * a * a);
    EXPECT_EQ((MI{{2, 0}, {0, 3}}).power(3), (MI{{8, 0}, {0, 27}}));
    expectError<DimensionError>([] { (void)M(2, 3).power(2); }, "Matrix must be square (2x3).");
}
