// Unit tests for the Parser: every grammar rule, operator precedence and
// associativity, matrix literals, statements, and syntax error locations.
#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <string>

#include "minilab/Ast.hpp"
#include "minilab/Errors.hpp"
#include "minilab/Parser.hpp"

using namespace minilab;

namespace {

// Parses one statement and returns its printed form.
std::string tree(const std::string& source) {
    const Program program = parse(source);
    EXPECT_EQ(program.statements.size(), 1u) << source;
    return program.statements.empty() ? "" : program.statements[0]->toString();
}

// ScalarCalc is a test-only visitor that evaluates scalar arithmetic, so the
// precedence tests can check numeric results before the real evaluator exists.
class ScalarCalc : public ExprVisitor {
public:
    Value visit(const NumberExpr& n) override { return Value::scalar(n.value()); }
    Value visit(const UnaryExpr& n) override {
        const double v = eval(n.operand());
        return Value::scalar(n.op() == UnaryOp::Negate ? -v : v);
    }
    Value visit(const BinaryExpr& n) override {
        const double a = eval(n.lhs());
        const double b = eval(n.rhs());
        switch (n.op()) {
            case BinaryOp::Add: return Value::scalar(a + b);
            case BinaryOp::Subtract: return Value::scalar(a - b);
            case BinaryOp::MatMul:
            case BinaryOp::ElemMul: return Value::scalar(a * b);
            case BinaryOp::Divide:
            case BinaryOp::ElemDiv: return Value::scalar(a / b);
            case BinaryOp::LeftDivide: return Value::scalar(b / a);
            case BinaryOp::Power:
            case BinaryOp::ElemPow: return Value::scalar(std::pow(a, b));
        }
        throw std::logic_error("unknown op");
    }
    Value visit(const PostfixTransposeExpr& n) override { return n.operand().accept(*this); }
    Value visit(const IdentExpr&) override { throw std::logic_error("not scalar"); }
    Value visit(const MatrixExpr&) override { throw std::logic_error("not scalar"); }
    Value visit(const RangeExpr&) override { throw std::logic_error("not scalar"); }
    Value visit(const CallOrIndexExpr&) override { throw std::logic_error("not scalar"); }
    Value visit(const ColonExpr&) override { throw std::logic_error("not scalar"); }

    double eval(const Expr& e) { return e.accept(*this).matrix()(0, 0); }
};

double calc(const std::string& source) {
    const Program program = parse(source);
    const auto* stmt = dynamic_cast<const ExprStmt*>(program.statements.at(0).get());
    EXPECT_NE(stmt, nullptr) << source;
    ScalarCalc calc;
    return calc.eval(stmt->expr());
}

void expectSyntaxError(const std::string& source, const std::string& message, int line,
                       int column) {
    try {
        parse(source);
        FAIL() << "expected a SyntaxError for: " << source;
    } catch (const SyntaxError& e) {
        EXPECT_EQ(std::string(e.what()), message) << source;
        EXPECT_EQ(e.line(), line) << source;
        EXPECT_EQ(e.column(), column) << source;
    }
}

}  // namespace

// ---- Precedence (values from the spec, matching MATLAB) ------------------------

TEST(ParserPrecedence, SpecExamples) {
    EXPECT_EQ(calc("2 + 3 * 4"), 14);
    EXPECT_EQ(calc("-2^2"), -4);
    EXPECT_EQ(calc("2^3^2"), 64);
}

TEST(ParserPrecedence, SpecExamplesTreeShape) {
    EXPECT_EQ(tree("2 + 3 * 4"), "(+ 2 (* 3 4))");
    EXPECT_EQ(tree("-2^2"), "(- (^ 2 2))");
    EXPECT_EQ(tree("2^3^2"), "(^ (^ 2 3) 2)");
}

TEST(ParserPrecedence, MoreArithmetic) {
    EXPECT_EQ(calc("(2 + 3) * 4"), 20);
    EXPECT_EQ(calc("10 - 4 - 3"), 3);
    EXPECT_EQ(calc("8 / 2 / 2"), 2);
    EXPECT_EQ(calc("2 * 3 / 4"), 1.5);
    EXPECT_EQ(calc("2^-1"), 0.5);
    EXPECT_EQ(calc("-2^-2"), -0.25);
    EXPECT_EQ(calc("2 * -3"), -6);
    EXPECT_EQ(calc("--3"), 3);
    EXPECT_EQ(calc("2 \\ 6"), 3);
    EXPECT_EQ(calc("1 + 2 .* 3 .^ 2"), 19);
}

// ---- Expressions, rule by rule -----------------------------------------------

TEST(ParserRules, Primary) {
    EXPECT_EQ(tree("42"), "42");
    EXPECT_EQ(tree("0.5"), "0.5");
    EXPECT_EQ(tree("x"), "x");
    EXPECT_EQ(tree("((x))"), "x");
}

TEST(ParserRules, Range) {
    EXPECT_EQ(tree("1:5"), "(: 1 5)");
    EXPECT_EQ(tree("0:0.5:2"), "(: 0 0.5 2)");
    EXPECT_EQ(tree("1:n+1"), "(: 1 (+ n 1))");
    EXPECT_EQ(tree("-1:2*3"), "(: (- 1) (* 2 3))");
    EXPECT_EQ(tree("(1:3)'"), "(' (: 1 3))");
}

TEST(ParserRules, AdditiveIsLeftAssociative) {
    EXPECT_EQ(tree("a - b + c"), "(+ (- a b) c)");
}

TEST(ParserRules, MultiplicativeOperators) {
    EXPECT_EQ(tree("a * b / c"), "(/ (* a b) c)");
    EXPECT_EQ(tree("a .* b ./ c"), "(./ (.* a b) c)");
    EXPECT_EQ(tree("A \\ b"), "(\\ A b)");
    EXPECT_EQ(tree("a + b * c - d"), "(- (+ a (* b c)) d)");
}

TEST(ParserRules, Unary) {
    EXPECT_EQ(tree("-x"), "(- x)");
    EXPECT_EQ(tree("+x"), "(+ x)");
    EXPECT_EQ(tree("- -x"), "(- (- x))");
    EXPECT_EQ(tree("-a * b"), "(* (- a) b)");
}

TEST(ParserRules, PowerAndTranspose) {
    EXPECT_EQ(tree("a .^ 2"), "(.^ a 2)");
    EXPECT_EQ(tree("a ^ -b"), "(^ a (- b))");
    EXPECT_EQ(tree("A'^2"), "(^ (' A) 2)");
    EXPECT_EQ(tree("A^2'"), "(' (^ A 2))");  // MATLAB: ^ and ' share a level, left to right
    EXPECT_EQ(tree("2^x(3)"), "(^ 2 x(3))");
    EXPECT_EQ(tree("A''"), "(' (' A))");
    EXPECT_EQ(tree("(A + B)'"), "(' (+ A B))");
    EXPECT_EQ(tree("A' * A"), "(* (' A) A)");
}

TEST(ParserRules, CallOrIndex) {
    EXPECT_EQ(tree("f()"), "f()");
    EXPECT_EQ(tree("zeros(2, 3)"), "zeros(2, 3)");
    EXPECT_EQ(tree("A(2, :)"), "A(2, :)");
    EXPECT_EQ(tree("A(:, 1)"), "A(:, 1)");
    EXPECT_EQ(tree("A(:)"), "A(:)");
    EXPECT_EQ(tree("A(1:2, end_)"), "A((: 1 2), end_)");
    EXPECT_EQ(tree("inv(A)' * b"), "(* (' inv(A)) b)");
    EXPECT_EQ(tree("f(g(1), [1 2])"), "f(g(1), [1, 2])");
}

TEST(ParserRules, CallNodeKeepsNameAndArgs) {
    const Program p = parse("A(2, :)");
    const auto& stmt = dynamic_cast<const ExprStmt&>(*p.statements[0]);
    const auto& call = dynamic_cast<const CallOrIndexExpr&>(stmt.expr());
    EXPECT_EQ(call.name(), "A");
    ASSERT_EQ(call.args().size(), 2u);
    EXPECT_NE(dynamic_cast<const NumberExpr*>(call.args()[0].get()), nullptr);
    EXPECT_NE(dynamic_cast<const ColonExpr*>(call.args()[1].get()), nullptr);
}

// ---- Matrix literals ------------------------------------------------------------

TEST(ParserMatrix, Basic) {
    EXPECT_EQ(tree("[1 2; 3 4]"), "[1, 2; 3, 4]");
    EXPECT_EQ(tree("[1, 2, 3]"), "[1, 2, 3]");
    EXPECT_EQ(tree("[5; 6]"), "[5; 6]");
    EXPECT_EQ(tree("[]"), "[]");
}

TEST(ParserMatrix, WhitespaceAndSigns) {
    EXPECT_EQ(tree("[1 -2]"), "[1, (- 2)]");
    EXPECT_EQ(tree("[1 - 2]"), "[(- 1 2)]");
    EXPECT_EQ(tree("[a' b']"), "[(' a), (' b)]");
    EXPECT_EQ(tree("[a (1)]"), "[a, 1]");
    EXPECT_EQ(tree("[a(1)]"), "[a(1)]");
    EXPECT_EQ(tree("[1:3]"), "[(: 1 3)]");
}

TEST(ParserMatrix, Nested) {
    EXPECT_EQ(tree("[[1 2] 3]"), "[[1, 2], 3]");
    EXPECT_EQ(tree("[A; [7 8]]"), "[A; [7, 8]]");
    EXPECT_EQ(tree("[[1; 2] [3; 4]]"), "[[1; 2], [3; 4]]");
}

TEST(ParserMatrix, NewlineRowsAndExtraSeparators) {
    EXPECT_EQ(tree("[1 2\n3 4]"), "[1, 2; 3, 4]");
    EXPECT_EQ(tree("[\n 1 2 % row one\n 3 4\n]"), "[1, 2; 3, 4]");
    EXPECT_EQ(tree("[1 2;]"), "[1, 2]");
    EXPECT_EQ(tree("[1, 2,]"), "[1, 2]");
    EXPECT_EQ(tree("[;;]"), "[]");
}

// ---- Statements and programs --------------------------------------------------

TEST(ParserStatements, Kinds) {
    const Program p = parse("x = 1\nA(1, 2) = 5\nx + 1");
    ASSERT_EQ(p.statements.size(), 3u);
    EXPECT_NE(dynamic_cast<const AssignStmt*>(p.statements[0].get()), nullptr);
    EXPECT_NE(dynamic_cast<const IndexAssignStmt*>(p.statements[1].get()), nullptr);
    EXPECT_NE(dynamic_cast<const ExprStmt*>(p.statements[2].get()), nullptr);
    EXPECT_EQ(p.toString(), "x = 1\nA(1, 2) = 5\n(+ x 1)");
}

TEST(ParserStatements, IndexAssignment) {
    EXPECT_EQ(tree("A(2, :) = [0 0]"), "A(2, :) = [0, 0]");
    EXPECT_EQ(tree("A([1 2]) = 0"), "A([1, 2]) = 0");
    EXPECT_EQ(tree("A(1) + 1"), "(+ A(1) 1)");  // not an assignment
}

TEST(ParserStatements, SemicolonSuppressesOutput) {
    const Program p = parse("a = 1; b = 2, c = 3\nd = 4;");
    ASSERT_EQ(p.statements.size(), 4u);
    EXPECT_TRUE(p.statements[0]->suppressOutput());
    EXPECT_FALSE(p.statements[1]->suppressOutput());
    EXPECT_FALSE(p.statements[2]->suppressOutput());
    EXPECT_TRUE(p.statements[3]->suppressOutput());
    EXPECT_EQ(p.toString(), "a = 1;\nb = 2\nc = 3\nd = 4;");
}

TEST(ParserStatements, SpecSession) {
    const Program p = parse(
        "A = [1 2; 3 4]\nB = A' * A;\nx = inv(A) * [5; 6]\nA .* A\nv = 1:5\nA * [1 2 3]");
    EXPECT_EQ(p.toString(),
              "A = [1, 2; 3, 4]\n"
              "B = (* (' A) A);\n"
              "x = (* inv(A) [5; 6])\n"
              "(.* A A)\n"
              "v = (: 1 5)\n"
              "(* A [1, 2, 3])");
}

TEST(ParserStatements, EmptyStatementsAreSkipped) {
    EXPECT_TRUE(parse("").statements.empty());
    EXPECT_TRUE(parse("\n\n;;,\n% just a comment\n").statements.empty());
    EXPECT_EQ(parse("\n x = 1 \n\n").statements.size(), 1u);
}

TEST(ParserStatements, PositionsAreRecorded) {
    const Program p = parse("a = 1\n  b + c");
    EXPECT_EQ(p.statements[1]->line(), 2);
    EXPECT_EQ(p.statements[1]->column(), 3);
    const auto& stmt = dynamic_cast<const ExprStmt&>(*p.statements[1]);
    EXPECT_EQ(stmt.expr().line(), 2);
    EXPECT_EQ(stmt.expr().column(), 5);  // the '+' operator
}

// ---- Syntax errors ----------------------------------------------------------------

TEST(ParserErrors, UnexpectedToken) {
    expectSyntaxError("y = (1+]", "Unexpected ']' at line 1, column 8.", 1, 8);
    expectSyntaxError("1 2", "Unexpected '2' at line 1, column 3.", 1, 3);
    expectSyntaxError("= 3", "Unexpected '=' at line 1, column 1.", 1, 1);
    expectSyntaxError("3 = x", "Unexpected '=' at line 1, column 3.", 1, 3);
    expectSyntaxError("f(1,)", "Unexpected ')' at line 1, column 5.", 1, 5);
    expectSyntaxError("x = :", "Unexpected ':' at line 1, column 5.", 1, 5);
    expectSyntaxError("[1 2]]", "Unexpected ']' at line 1, column 6.", 1, 6);
}

TEST(ParserErrors, IndexingOnlyAfterAName) {
    expectSyntaxError("A(1)(2)", "Unexpected '(' at line 1, column 5.", 1, 5);
    expectSyntaxError("(A)(1)", "Unexpected '(' at line 1, column 4.", 1, 4);
    expectSyntaxError("A'(1)", "Unexpected '(' at line 1, column 3.", 1, 3);
}

TEST(ParserErrors, EndOfInputAndLine) {
    expectSyntaxError("x = ", "Unexpected end of input at line 1, column 5.", 1, 5);
    expectSyntaxError("x = [1 2", "Unexpected end of input at line 1, column 9.", 1, 9);
    expectSyntaxError("x = (1 + 2", "Unexpected end of input at line 1, column 11.", 1, 11);
    expectSyntaxError("x = 1 +\ny = 2", "Unexpected end of line at line 1, column 8.", 1, 8);
}

TEST(ParserErrors, ReportsLaterLines) {
    expectSyntaxError("a = 1\nb = 2\nc = (3 *)", "Unexpected ')' at line 3, column 9.", 3, 9);
    expectSyntaxError("A = [1 2\n3 ]]", "Unexpected ']' at line 2, column 4.", 2, 4);
}

TEST(ParserErrors, LexerErrorsPropagate) {
    expectSyntaxError("x = 1 $", "Invalid character '$' at line 1, column 7.", 1, 7);
}
