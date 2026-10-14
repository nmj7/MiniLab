#pragma once

#include <optional>
#include <string>
#include <vector>

#include "minilab/Ast.hpp"
#include "minilab/Builtins.hpp"
#include "minilab/Environment.hpp"

namespace minilab {

// Evaluator executes parsed statements. It implements ExprVisitor, so each
// expression node type has its own visit method that computes a Value, and
// StmtVisitor, so each statement type has its own visit method that updates
// the environment.
//
// It owns the session's Environment (including `ans`) and resolves name(args)
// at run time: a variable with that name means indexing, otherwise a
// built-in from the registry is called. It also owns the session state that
// built-ins reach through CallContext: warnings, text output (from who), the
// latest plot, and the random number generator.
//
// execute() runs one statement inside a copy-on-failure guard: if the
// statement throws, the environment is restored to its state before the
// statement, so a failed command never leaves partial changes behind.
class Evaluator : public ExprVisitor, public StmtVisitor {
public:
    // A value the statement asks to show, with the name it is shown under.
    struct Display {
        std::string name;
        Value value;
    };

    explicit Evaluator(const BuiltinRegistry& builtins = BuiltinRegistry::standard());

    // Runs one statement. Returns what to display, or nothing when the
    // statement ended in a semicolon. Throws MiniLabError on failure.
    std::optional<Display> execute(const Stmt& stmt);

    // Warnings raised since the last call, in order (without "Warning: ").
    std::vector<std::string> takeWarnings();

    // Text printed by built-ins such as who since the last call.
    std::vector<std::string> takeMessages();

    // The data of the most recent plot() call since the last call, if any.
    std::optional<PlotData> takePlot();

    Environment& environment() { return env_; }
    const Environment& environment() const { return env_; }

    // ---- ExprVisitor ----
    Value visit(const NumberExpr& node) override;
    Value visit(const IdentExpr& node) override;
    Value visit(const MatrixExpr& node) override;
    Value visit(const UnaryExpr& node) override;
    Value visit(const BinaryExpr& node) override;
    Value visit(const RangeExpr& node) override;
    Value visit(const PostfixTransposeExpr& node) override;
    Value visit(const CallOrIndexExpr& node) override;
    Value visit(const ColonExpr& node) override;

    // ---- StmtVisitor ----
    void visit(const AssignStmt& stmt) override;
    void visit(const IndexAssignStmt& stmt) override;
    void visit(const ExprStmt& stmt) override;

private:
    // One evaluated index argument: `all` for a bare ':', otherwise the
    // index values (1-based, as written by the user).
    struct IndexArg {
        bool all = false;
        Matrix<double> values;
    };

    Value evaluate(const Expr& expr);
    std::vector<IndexArg> evaluateIndices(const std::vector<ExprPtr>& args);
    static Matrix<double> indexGet(const Matrix<double>& m, const std::vector<IndexArg>& indices);
    static Matrix<double> indexSet(Matrix<double> m, const std::vector<IndexArg>& indices,
                                   const Matrix<double>& value);
    std::optional<Value> callBuiltin(const std::string& name, const std::vector<Value>& args);
    std::optional<Value> evaluateCall(const CallOrIndexExpr& node);
    void show(const Stmt& stmt, const std::string& name, const Value& value);

    const BuiltinRegistry& builtins_;
    Environment env_;
    std::vector<std::string> warnings_;
    std::vector<std::string> messages_;
    std::optional<PlotData> plot_;
    std::mt19937_64 rng_{kDefaultRandomSeed};
    std::optional<Display> display_;
};

}  // namespace minilab
