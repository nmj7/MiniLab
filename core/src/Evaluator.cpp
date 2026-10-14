#include "minilab/Evaluator.hpp"

#include <cmath>
#include <limits>
#include <utility>

#include "minilab/Errors.hpp"

namespace minilab {

namespace {

using M = Matrix<double>;

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// The row vector start:step:stop, built from both ends so the last element
// lands exactly on `stop` when the step divides the interval, as in MATLAB.
M colonRange(double start, double step, double stop) {
    if (std::isnan(start) || std::isnan(step) || std::isnan(stop)) return M::scalar(kNaN);
    if (step == 0.0 || (step > 0 && start > stop) || (step < 0 && start < stop)) {
        return M(1, 0);
    }
    const double count = std::floor((stop - start) / step + 1e-10) + 1.0;
    if (!std::isfinite(count) || count > 1e9) {
        throw MiniLabError("Maximum variable size allowed by the program is exceeded.");
    }
    const auto n = static_cast<std::size_t>(count);
    double last = start + static_cast<double>(n - 1) * step;
    if (std::abs(last - stop) <= 1e-10 * std::max(1.0, std::abs(stop))) last = stop;

    M result(1, n);
    for (std::size_t i = 0; i < n; ++i) {
        result(0, i) = i < n / 2 ? start + static_cast<double>(i) * step
                                 : last - static_cast<double>(n - 1 - i) * step;
    }
    return result;
}

// A ^ B: scalar power, or a square matrix to a non-negative integer power.
M power(const M& base, const M& exponent) {
    if (base.isScalar() && exponent.isScalar()) {
        return M::scalar(std::pow(base(0, 0), exponent(0, 0)));
    }
    if (!exponent.isScalar() || !base.isSquare()) {
        throw DimensionError("Incorrect dimensions for raising a matrix to a power (" +
                             base.shapeString() + " ^ " + exponent.shapeString() +
                             "). Use .^ for element-wise power.");
    }
    const double e = exponent(0, 0);
    if (!(e >= 0) || e != std::floor(e) || e > 1e15) {
        throw MiniLabError("Matrix power requires a non-negative integer exponent.");
    }
    return base.power(static_cast<unsigned long long>(e));
}

}  // namespace

Evaluator::Evaluator(const BuiltinRegistry& builtins) : builtins_(builtins) {}

std::optional<Evaluator::Display> Evaluator::execute(const Stmt& stmt) {
    display_.reset();
    Environment snapshot = env_;
    try {
        stmt.accept(*this);
    } catch (...) {
        env_ = std::move(snapshot);
        display_.reset();
        throw;
    }
    return std::exchange(display_, std::nullopt);
}

std::vector<std::string> Evaluator::takeWarnings() { return std::exchange(warnings_, {}); }

Value Evaluator::evaluate(const Expr& expr) { return expr.accept(*this); }

Value Evaluator::callBuiltin(const std::string& name, const std::vector<Value>& args) {
    CallContext context{warnings_};
    return builtins_.call(name, args, context);
}

void Evaluator::show(const Stmt& stmt, const std::string& name, const Value& value) {
    if (!stmt.suppressOutput()) display_ = Display{name, value};
}

// ---- Expressions ---------------------------------------------------------------

Value Evaluator::visit(const NumberExpr& node) { return Value::scalar(node.value()); }

// A variable if one exists, otherwise a built-in called with no arguments.
Value Evaluator::visit(const IdentExpr& node) {
    if (const Value* value = env_.find(node.name())) return *value;
    if (builtins_.find(node.name())) return callBuiltin(node.name(), {});
    throw UndefinedNameError("Unrecognized function or variable '" + node.name() + "'.");
}

// Each row is joined horizontally, then the rows are stacked.
Value Evaluator::visit(const MatrixExpr& node) {
    std::vector<M> rows;
    rows.reserve(node.rows().size());
    for (const auto& row : node.rows()) {
        std::vector<M> parts;
        parts.reserve(row.size());
        for (const auto& element : row) parts.push_back(evaluate(*element).matrix());
        rows.push_back(M::horzcat(parts));
    }
    return Value(M::vertcat(rows));
}

Value Evaluator::visit(const UnaryExpr& node) {
    const Value operand = evaluate(node.operand());
    if (node.op() == UnaryOp::Plus) return operand;
    return Value(-operand.matrix());
}

Value Evaluator::visit(const BinaryExpr& node) {
    const Value lhs = evaluate(node.lhs());
    const Value rhs = evaluate(node.rhs());
    const M& a = lhs.matrix();
    const M& b = rhs.matrix();

    switch (node.op()) {
        case BinaryOp::Add: return Value(a + b);
        case BinaryOp::Subtract: return Value(a - b);
        case BinaryOp::MatMul: return Value(a * b);
        case BinaryOp::ElemMul: return Value(a.elementMul(b));
        case BinaryOp::ElemDiv: return Value(a.elementDiv(b));
        case BinaryOp::ElemPow: return Value(a.elementPow(b));
        case BinaryOp::Power: return Value(power(a, b));
        case BinaryOp::Divide:
            if (!b.isScalar()) {
                throw DimensionError("Right division requires a scalar divisor (" +
                                     a.shapeString() + " / " + b.shapeString() + ").");
            }
            return Value(a.elementDiv(b));
        case BinaryOp::LeftDivide:
            if (a.isScalar()) return Value(b.elementDiv(a));
            try {
                return Value(a.solve(b));
            } catch (const SingularMatrixError& e) {
                warnings_.push_back(e.what());
                return Value(M(a.cols(), b.cols(), kInf));
            }
    }
    throw MiniLabError("Unknown binary operator.");
}

Value Evaluator::visit(const RangeExpr& node) {
    auto scalarOperand = [this](const Expr& expr) {
        const Value value = evaluate(expr);
        if (!value.matrix().isScalar()) {
            throw DimensionError("Range operands must be scalars (got " +
                                 value.matrix().shapeString() + ").");
        }
        return value.matrix()(0, 0);
    };
    const double start = scalarOperand(node.start());
    const double step = node.step() ? scalarOperand(*node.step()) : 1.0;
    const double stop = scalarOperand(node.stop());
    return Value(colonRange(start, step, stop));
}

Value Evaluator::visit(const PostfixTransposeExpr& node) {
    return Value(evaluate(node.operand()).matrix().transpose());
}

// name(args): indexing when `name` is a variable, otherwise a built-in call.
Value Evaluator::visit(const CallOrIndexExpr& node) {
    if (env_.has(node.name())) {
        throw MiniLabError("Indexing into variables is not supported yet.");  // Milestone 4
    }
    if (!builtins_.find(node.name())) {
        throw UndefinedNameError("Unrecognized function or variable '" + node.name() + "'.");
    }
    std::vector<Value> args;
    args.reserve(node.args().size());
    for (const auto& arg : node.args()) args.push_back(evaluate(*arg));
    return callBuiltin(node.name(), args);
}

Value Evaluator::visit(const ColonExpr&) {
    throw MiniLabError("A bare ':' can only be used as an index.");
}

// ---- Statements ------------------------------------------------------------------

void Evaluator::visit(const AssignStmt& stmt) {
    Value value = evaluate(stmt.value());
    env_.set(stmt.name(), value);
    show(stmt, stmt.name(), value);
}

void Evaluator::visit(const IndexAssignStmt&) {
    throw MiniLabError("Indexed assignment is not supported yet.");  // Milestone 4
}

// A bare variable name displays under its own name and leaves `ans` alone,
// as in MATLAB. Any other expression is stored in `ans`.
void Evaluator::visit(const ExprStmt& stmt) {
    if (const auto* ident = dynamic_cast<const IdentExpr*>(&stmt.expr())) {
        if (const Value* value = env_.find(ident->name())) {
            show(stmt, ident->name(), *value);
            return;
        }
    }
    Value value = evaluate(stmt.expr());
    env_.set("ans", value);
    show(stmt, "ans", value);
}

}  // namespace minilab
