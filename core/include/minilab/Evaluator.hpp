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
// built-in from the registry is called.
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
    Value evaluate(const Expr& expr);
    Value callBuiltin(const std::string& name, const std::vector<Value>& args);
    void show(const Stmt& stmt, const std::string& name, const Value& value);

    const BuiltinRegistry& builtins_;
    Environment env_;
    std::vector<std::string> warnings_;
    std::optional<Display> display_;
};

}  // namespace minilab
