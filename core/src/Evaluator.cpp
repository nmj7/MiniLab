#include "minilab/Evaluator.hpp"

#include <algorithm>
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

bool isVector(const M& m) { return m.rows() == 1 || m.cols() == 1; }

// Element k of `m` in column-major (MATLAB) order, for reading and writing.
double columnMajor(const M& m, std::size_t k) { return m(k % m.rows(), k / m.rows()); }
double& columnMajor(M& m, std::size_t k) { return m(k % m.rows(), k / m.rows()); }

[[noreturn]] void tooManyOutputs(const std::string& name) {
    throw MiniLabError("Too many output arguments for '" + name + "'.");
}

Value requireValue(std::optional<Value> value, const std::string& name) {
    if (!value) tooManyOutputs(name);
    return std::move(*value);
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

std::vector<std::string> Evaluator::takeMessages() { return std::exchange(messages_, {}); }

std::optional<PlotData> Evaluator::takePlot() { return std::exchange(plot_, std::nullopt); }

Value Evaluator::evaluate(const Expr& expr) { return expr.accept(*this); }

std::optional<Value> Evaluator::callBuiltin(const std::string& name,
                                            const std::vector<Value>& args) {
    CallContext context{env_, warnings_, messages_, plot_, rng_};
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
    if (builtins_.find(node.name())) return requireValue(callBuiltin(node.name(), {}), node.name());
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

Value Evaluator::visit(const CallOrIndexExpr& node) {
    return requireValue(evaluateCall(node), node.name());
}

// name(args): indexing when `name` is a variable, otherwise a built-in call.
// Returns nothing for built-ins that produce no value, such as plot.
std::optional<Value> Evaluator::evaluateCall(const CallOrIndexExpr& node) {
    if (env_.has(node.name())) {
        const std::vector<IndexArg> indices = evaluateIndices(node.args());
        const Value* variable = env_.find(node.name());  // look up again: an index may call clear
        if (!variable) {
            throw UndefinedNameError("Unrecognized function or variable '" + node.name() + "'.");
        }
        return Value(indexGet(variable->matrix(), indices));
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

// name(indices) = value. The variable must already exist and the indices
// must lie inside it; growing a matrix by assignment is not supported.
void Evaluator::visit(const IndexAssignStmt& stmt) {
    if (!env_.has(stmt.name())) {
        throw UndefinedNameError("Unrecognized function or variable '" + stmt.name() + "'.");
    }
    const Value value = evaluate(stmt.value());
    const std::vector<IndexArg> indices = evaluateIndices(stmt.indices());
    const Value* current = env_.find(stmt.name());
    if (!current) {
        throw UndefinedNameError("Unrecognized function or variable '" + stmt.name() + "'.");
    }
    Value updated(indexSet(current->matrix(), indices, value.matrix()));
    env_.set(stmt.name(), updated);
    show(stmt, stmt.name(), updated);
}

// A bare variable name displays under its own name and leaves `ans` alone,
// as in MATLAB. A built-in that returns nothing (clear, plot, who) shows
// nothing and leaves `ans` alone. Any other expression is stored in `ans`.
void Evaluator::visit(const ExprStmt& stmt) {
    const Expr& expr = stmt.expr();
    std::optional<Value> value;
    if (const auto* ident = dynamic_cast<const IdentExpr*>(&expr)) {
        if (const Value* variable = env_.find(ident->name())) {
            show(stmt, ident->name(), *variable);
            return;
        }
        if (builtins_.find(ident->name())) {
            value = callBuiltin(ident->name(), {});
        } else {
            value = evaluate(expr);  // raises the undefined-name error
        }
    } else if (const auto* call = dynamic_cast<const CallOrIndexExpr*>(&expr)) {
        value = evaluateCall(*call);
    } else {
        value = evaluate(expr);
    }
    if (!value) return;
    env_.set("ans", *value);
    show(stmt, "ans", *value);
}

// ---- Indexing --------------------------------------------------------------------

namespace {

// 0-based positions selected by one index argument, in column-major order of
// the index. `extent` is the size of the dimension being indexed, used for
// ':'. Positions are not range-checked here.
std::vector<std::size_t> positionsOf(bool all, const M& values, std::size_t extent,
                                     std::size_t argNumber) {
    std::vector<std::size_t> positions;
    if (all) {
        for (std::size_t i = 0; i < extent; ++i) positions.push_back(i);
        return positions;
    }
    for (std::size_t k = 0; k < values.numel(); ++k) {
        const double v = columnMajor(values, k);
        if (!std::isfinite(v) || v < 1 || v != std::floor(v)) {
            throw IndexError("Index in position " + std::to_string(argNumber) +
                             " is invalid. Array indices must be positive integers.");
        }
        positions.push_back(static_cast<std::size_t>(v) - 1);
    }
    return positions;
}

void checkLinearRange(const M& m, const std::vector<std::size_t>& positions) {
    for (std::size_t p : positions) {
        if (p >= m.numel()) {
            throw IndexError("Index (" + std::to_string(p + 1) + ") exceeds matrix dimensions (" +
                             m.shapeString() + ").");
        }
    }
}

// Reports the first out-of-range row and/or column as "Index (r,c) ...".
void checkRange(const M& m, const std::vector<std::size_t>& rows,
                const std::vector<std::size_t>& cols) {
    const auto badRow = std::find_if(rows.begin(), rows.end(),
                                     [&](std::size_t r) { return r >= m.rows(); });
    const auto badCol = std::find_if(cols.begin(), cols.end(),
                                     [&](std::size_t c) { return c >= m.cols(); });
    if (badRow == rows.end() && badCol == cols.end()) return;
    const std::size_t r = badRow != rows.end() ? *badRow : (rows.empty() ? 0 : rows.front());
    const std::size_t c = badCol != cols.end() ? *badCol : (cols.empty() ? 0 : cols.front());
    throw IndexError("Index (" + std::to_string(r + 1) + "," + std::to_string(c + 1) +
                     ") exceeds matrix dimensions (" + m.shapeString() + ").");
}

// Shape of A(idx) for a linear index: a vector A keeps its orientation when
// idx is a vector; otherwise the result takes idx's shape. A(:) is a column.
std::pair<std::size_t, std::size_t> linearResultShape(const M& m, bool all, const M& idx,
                                                      std::size_t count) {
    if (all) return {count, 1};
    if (isVector(m) && !m.isScalar() && isVector(idx)) {
        return m.rows() == 1 ? std::make_pair(std::size_t{1}, count)
                             : std::make_pair(count, std::size_t{1});
    }
    return {idx.rows(), idx.cols()};
}

void requireOneOrTwoIndices(std::size_t count) {
    if (count > 2) throw IndexError("Only one or two indices are supported, as in A(i) or A(i, j).");
}

}  // namespace

std::vector<Evaluator::IndexArg> Evaluator::evaluateIndices(const std::vector<ExprPtr>& args) {
    std::vector<IndexArg> indices;
    indices.reserve(args.size());
    for (const auto& arg : args) {
        if (dynamic_cast<const ColonExpr*>(arg.get())) {
            indices.push_back({true, M()});
        } else {
            indices.push_back({false, evaluate(*arg).matrix()});
        }
    }
    return indices;
}

// A(i) uses column-major linear indexing; A(i, j) selects rows and columns.
// ':' selects everything along its dimension, and A() is A.
M Evaluator::indexGet(const M& m, const std::vector<IndexArg>& indices) {
    requireOneOrTwoIndices(indices.size());
    if (indices.empty()) return m;
    if (indices.size() == 1) {
        const IndexArg& index = indices[0];
        const auto positions = positionsOf(index.all, index.values, m.numel(), 1);
        checkLinearRange(m, positions);
        const auto [r, c] = linearResultShape(m, index.all, index.values, positions.size());
        M out(r, c);
        for (std::size_t k = 0; k < positions.size(); ++k) {
            columnMajor(out, k) = columnMajor(m, positions[k]);
        }
        return out;
    }
    const auto rows = positionsOf(indices[0].all, indices[0].values, m.rows(), 1);
    const auto cols = positionsOf(indices[1].all, indices[1].values, m.cols(), 2);
    checkRange(m, rows, cols);
    M out(rows.size(), cols.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        for (std::size_t j = 0; j < cols.size(); ++j) out(i, j) = m(rows[i], cols[j]);
    }
    return out;
}

// Writes `value` into the selected elements, in column-major order of the
// selection. A scalar value fills every selected element.
M Evaluator::indexSet(M m, const std::vector<IndexArg>& indices, const M& value) {
    requireOneOrTwoIndices(indices.size());
    if (indices.empty()) throw IndexError("Indexed assignment needs at least one index.");

    std::vector<std::size_t> targets;  // linear column-major positions in m
    std::string leftShape;
    if (indices.size() == 1) {
        const IndexArg& index = indices[0];
        targets = positionsOf(index.all, index.values, m.numel(), 1);
        checkLinearRange(m, targets);
        const auto [r, c] = linearResultShape(m, index.all, index.values, targets.size());
        leftShape = std::to_string(r) + "x" + std::to_string(c);
    } else {
        const auto rows = positionsOf(indices[0].all, indices[0].values, m.rows(), 1);
        const auto cols = positionsOf(indices[1].all, indices[1].values, m.cols(), 2);
        checkRange(m, rows, cols);
        for (std::size_t c : cols) {
            for (std::size_t r : rows) targets.push_back(c * m.rows() + r);
        }
        leftShape = std::to_string(rows.size()) + "x" + std::to_string(cols.size());
    }

    if (!value.isScalar() && value.numel() != targets.size()) {
        throw DimensionError("Unable to perform assignment because the left side is " +
                             leftShape + " and the right side is " + value.shapeString() + ".");
    }
    for (std::size_t k = 0; k < targets.size(); ++k) {
        columnMajor(m, targets[k]) = value.isScalar() ? value(0, 0) : columnMajor(value, k);
    }
    return m;
}

}  // namespace minilab
