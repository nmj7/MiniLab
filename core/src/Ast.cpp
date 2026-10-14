#include "minilab/Ast.hpp"

#include <cstdio>

namespace minilab {

namespace {

std::string joinArgs(const std::vector<ExprPtr>& args) {
    std::string out;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) out += ", ";
        out += args[i]->toString();
    }
    return out;
}

}  // namespace

const char* binaryOpSymbol(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return "+";
        case BinaryOp::Subtract: return "-";
        case BinaryOp::MatMul: return "*";
        case BinaryOp::Divide: return "/";
        case BinaryOp::LeftDivide: return "\\";
        case BinaryOp::ElemMul: return ".*";
        case BinaryOp::ElemDiv: return "./";
        case BinaryOp::Power: return "^";
        case BinaryOp::ElemPow: return ".^";
    }
    return "?";
}

std::string NumberExpr::toString() const {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.15g", value_);
    return buffer;
}

std::string MatrixExpr::toString() const {
    std::string out = "[";
    for (std::size_t r = 0; r < rows_.size(); ++r) {
        if (r > 0) out += "; ";
        out += joinArgs(rows_[r]);
    }
    return out + "]";
}

std::string UnaryExpr::toString() const {
    return std::string("(") + (op_ == UnaryOp::Negate ? "-" : "+") + " " + operand_->toString() +
           ")";
}

std::string BinaryExpr::toString() const {
    return std::string("(") + binaryOpSymbol(op_) + " " + lhs_->toString() + " " +
           rhs_->toString() + ")";
}

std::string RangeExpr::toString() const {
    std::string out = "(: " + start_->toString();
    if (step_) out += " " + step_->toString();
    return out + " " + stop_->toString() + ")";
}

std::string PostfixTransposeExpr::toString() const {
    return "(' " + operand_->toString() + ")";
}

std::string CallOrIndexExpr::toString() const {
    return name_ + "(" + joinArgs(args_) + ")";
}

std::string AssignStmt::toString() const {
    return name_ + " = " + value_->toString() + suffix();
}

std::string IndexAssignStmt::toString() const {
    return name_ + "(" + joinArgs(indices_) + ") = " + value_->toString() + suffix();
}

std::string Program::toString() const {
    std::string out;
    for (std::size_t i = 0; i < statements.size(); ++i) {
        if (i > 0) out += "\n";
        out += statements[i]->toString();
    }
    return out;
}

}  // namespace minilab
