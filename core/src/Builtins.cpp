#include "minilab/Builtins.hpp"

#include <limits>
#include <utility>

#include "minilab/Errors.hpp"

namespace minilab {

namespace {

using M = Matrix<double>;

const char* const kSingularWarning = "Matrix is singular to working precision.";

// inv(A): the inverse of a square matrix. A singular matrix gives an Inf
// matrix and a warning, as in MATLAB.
Value builtinInv(const std::vector<Value>& args, CallContext& context) {
    const M& a = args[0].matrix();
    try {
        return Value(a.inverse());
    } catch (const SingularMatrixError&) {
        context.warnings.push_back(kSingularWarning);
        return Value(M(a.rows(), a.cols(), std::numeric_limits<double>::infinity()));
    }
}

BuiltinRegistry makeStandardRegistry() {
    BuiltinRegistry registry;
    registry.add({"inv", 1, 1, builtinInv});
    return registry;
}

}  // namespace

const BuiltinRegistry& BuiltinRegistry::standard() {
    static const BuiltinRegistry registry = makeStandardRegistry();
    return registry;
}

void BuiltinRegistry::add(Builtin builtin) {
    std::string name = builtin.name;
    entries_[std::move(name)] = std::move(builtin);
}

const Builtin* BuiltinRegistry::find(const std::string& name) const {
    const auto it = entries_.find(name);
    return it == entries_.end() ? nullptr : &it->second;
}

Value BuiltinRegistry::call(const std::string& name, const std::vector<Value>& args,
                            CallContext& context) const {
    const Builtin* builtin = find(name);
    if (!builtin) throw UndefinedNameError("Unrecognized function or variable '" + name + "'.");
    if (args.size() > builtin->maxArgs) {
        throw ArgumentError("Too many input arguments for '" + name + "'.");
    }
    if (args.size() < builtin->minArgs) {
        throw ArgumentError("Not enough input arguments for '" + name + "'.");
    }
    return builtin->fn(args, context);
}

}  // namespace minilab
