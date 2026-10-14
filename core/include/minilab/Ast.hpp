#pragma once

#include <memory>
#include <string>
#include <vector>

#include "minilab/Value.hpp"

namespace minilab {

// ---------------------------------------------------------------------------
// The abstract syntax tree. Expressions and statements are two small class
// hierarchies; each concrete node implements accept() by calling the matching
// visit() overload on a visitor, so new operations over the tree (evaluation,
// printing, analysis) are added as visitors without touching the nodes.
// Children are owned through std::unique_ptr. Every node records the line
// and column where it starts, for runtime error messages.
// ---------------------------------------------------------------------------

class NumberExpr;
class IdentExpr;
class MatrixExpr;
class UnaryExpr;
class BinaryExpr;
class RangeExpr;
class PostfixTransposeExpr;
class CallOrIndexExpr;
class ColonExpr;

// ExprVisitor is the interface the evaluator implements: one visit method per
// expression node type, each returning the node's value.
class ExprVisitor {
public:
    virtual ~ExprVisitor() = default;
    virtual Value visit(const NumberExpr& node) = 0;
    virtual Value visit(const IdentExpr& node) = 0;
    virtual Value visit(const MatrixExpr& node) = 0;
    virtual Value visit(const UnaryExpr& node) = 0;
    virtual Value visit(const BinaryExpr& node) = 0;
    virtual Value visit(const RangeExpr& node) = 0;
    virtual Value visit(const PostfixTransposeExpr& node) = 0;
    virtual Value visit(const CallOrIndexExpr& node) = 0;
    virtual Value visit(const ColonExpr& node) = 0;
};

// Expr is the abstract base of every expression node.
class Expr {
public:
    Expr(int line, int column) : line_(line), column_(column) {}
    virtual ~Expr() = default;
    Expr(const Expr&) = delete;
    Expr& operator=(const Expr&) = delete;

    virtual Value accept(ExprVisitor& visitor) const = 0;

    // A compact prefix form such as "(+ 2 (* 3 4))", used by parser tests
    // and for debugging.
    virtual std::string toString() const = 0;

    int line() const { return line_; }
    int column() const { return column_; }

private:
    int line_;
    int column_;
};

using ExprPtr = std::unique_ptr<Expr>;

// A numeric literal such as 3, 0.5 or 1e-3.
class NumberExpr : public Expr {
public:
    NumberExpr(double value, int line, int column) : Expr(line, column), value_(value) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    double value() const { return value_; }

private:
    double value_;
};

// A bare name: a variable, a constant like pi, or a zero-argument built-in.
class IdentExpr : public Expr {
public:
    IdentExpr(std::string name, int line, int column)
        : Expr(line, column), name_(std::move(name)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override { return name_; }
    const std::string& name() const { return name_; }

private:
    std::string name_;
};

// A matrix literal [a, b; c, d], stored as rows of element expressions.
// Elements may themselves be matrices, which the evaluator concatenates.
class MatrixExpr : public Expr {
public:
    using Row = std::vector<ExprPtr>;
    MatrixExpr(std::vector<Row> rows, int line, int column)
        : Expr(line, column), rows_(std::move(rows)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    const std::vector<Row>& rows() const { return rows_; }

private:
    std::vector<Row> rows_;
};

enum class UnaryOp { Negate, Plus };

// A prefix -x or +x.
class UnaryExpr : public Expr {
public:
    UnaryExpr(UnaryOp op, ExprPtr operand, int line, int column)
        : Expr(line, column), op_(op), operand_(std::move(operand)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    UnaryOp op() const { return op_; }
    const Expr& operand() const { return *operand_; }

private:
    UnaryOp op_;
    ExprPtr operand_;
};

enum class BinaryOp {
    Add,         // +
    Subtract,    // -
    MatMul,      // *
    Divide,      // /
    LeftDivide,  // '\'
    ElemMul,     // .*
    ElemDiv,     // ./
    Power,       // ^
    ElemPow,     // .^
};

// The operator as written in source, e.g. ".*".
const char* binaryOpSymbol(BinaryOp op);

// An infix operation lhs op rhs.
class BinaryExpr : public Expr {
public:
    BinaryExpr(BinaryOp op, ExprPtr lhs, ExprPtr rhs, int line, int column)
        : Expr(line, column), op_(op), lhs_(std::move(lhs)), rhs_(std::move(rhs)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    BinaryOp op() const { return op_; }
    const Expr& lhs() const { return *lhs_; }
    const Expr& rhs() const { return *rhs_; }

private:
    BinaryOp op_;
    ExprPtr lhs_;
    ExprPtr rhs_;
};

// A range start:stop or start:step:stop. step() is null when omitted.
class RangeExpr : public Expr {
public:
    RangeExpr(ExprPtr start, ExprPtr step, ExprPtr stop, int line, int column)
        : Expr(line, column), start_(std::move(start)), step_(std::move(step)),
          stop_(std::move(stop)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    const Expr& start() const { return *start_; }
    const Expr* step() const { return step_.get(); }
    const Expr& stop() const { return *stop_; }

private:
    ExprPtr start_;
    ExprPtr step_;
    ExprPtr stop_;
};

// A transpose x'.
class PostfixTransposeExpr : public Expr {
public:
    PostfixTransposeExpr(ExprPtr operand, int line, int column)
        : Expr(line, column), operand_(std::move(operand)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    const Expr& operand() const { return *operand_; }

private:
    ExprPtr operand_;
};

// name(args). Whether this is a built-in call or indexing into a variable
// is decided by the evaluator at run time, not by the parser.
class CallOrIndexExpr : public Expr {
public:
    CallOrIndexExpr(std::string name, std::vector<ExprPtr> args, int line, int column)
        : Expr(line, column), name_(std::move(name)), args_(std::move(args)) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override;
    const std::string& name() const { return name_; }
    const std::vector<ExprPtr>& args() const { return args_; }

private:
    std::string name_;
    std::vector<ExprPtr> args_;
};

// A bare ':' used as an index argument, meaning "every row" or "every column".
class ColonExpr : public Expr {
public:
    ColonExpr(int line, int column) : Expr(line, column) {}
    Value accept(ExprVisitor& visitor) const override { return visitor.visit(*this); }
    std::string toString() const override { return ":"; }
};

// ---- Statements -------------------------------------------------------------

class AssignStmt;
class IndexAssignStmt;
class ExprStmt;

// StmtVisitor is implemented by whatever executes statements: one visit
// method per statement type.
class StmtVisitor {
public:
    virtual ~StmtVisitor() = default;
    virtual void visit(const AssignStmt& stmt) = 0;
    virtual void visit(const IndexAssignStmt& stmt) = 0;
    virtual void visit(const ExprStmt& stmt) = 0;
};

// Stmt is the abstract base of every statement. suppressOutput is true when
// the statement ended with a semicolon.
class Stmt {
public:
    Stmt(int line, int column) : line_(line), column_(column) {}
    virtual ~Stmt() = default;
    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

    virtual void accept(StmtVisitor& visitor) const = 0;

    // Source-like form, e.g. "x = (+ 1 2);" with a trailing ';' if suppressed.
    virtual std::string toString() const = 0;

    bool suppressOutput() const { return suppressOutput_; }
    void setSuppressOutput(bool suppress) { suppressOutput_ = suppress; }
    int line() const { return line_; }
    int column() const { return column_; }

protected:
    std::string suffix() const { return suppressOutput_ ? ";" : ""; }

private:
    int line_;
    int column_;
    bool suppressOutput_ = false;
};

using StmtPtr = std::unique_ptr<Stmt>;

// name = value
class AssignStmt : public Stmt {
public:
    AssignStmt(std::string name, ExprPtr value, int line, int column)
        : Stmt(line, column), name_(std::move(name)), value_(std::move(value)) {}
    void accept(StmtVisitor& visitor) const override { visitor.visit(*this); }
    std::string toString() const override;
    const std::string& name() const { return name_; }
    const Expr& value() const { return *value_; }

private:
    std::string name_;
    ExprPtr value_;
};

// name(args) = value
class IndexAssignStmt : public Stmt {
public:
    IndexAssignStmt(std::string name, std::vector<ExprPtr> indices, ExprPtr value, int line,
                    int column)
        : Stmt(line, column), name_(std::move(name)), indices_(std::move(indices)),
          value_(std::move(value)) {}
    void accept(StmtVisitor& visitor) const override { visitor.visit(*this); }
    std::string toString() const override;
    const std::string& name() const { return name_; }
    const std::vector<ExprPtr>& indices() const { return indices_; }
    const Expr& value() const { return *value_; }

private:
    std::string name_;
    std::vector<ExprPtr> indices_;
    ExprPtr value_;
};

// A bare expression; its value is stored in `ans`.
class ExprStmt : public Stmt {
public:
    ExprStmt(ExprPtr expr, int line, int column) : Stmt(line, column), expr_(std::move(expr)) {}
    void accept(StmtVisitor& visitor) const override { visitor.visit(*this); }
    std::string toString() const override { return expr_->toString() + suffix(); }
    const Expr& expr() const { return *expr_; }

private:
    ExprPtr expr_;
};

// Program is the parsed form of one chunk of source: its statements in order.
struct Program {
    std::vector<StmtPtr> statements;

    // Each statement's toString(), one per line.
    std::string toString() const;
};

}  // namespace minilab
