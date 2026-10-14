#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "minilab/Value.hpp"

namespace minilab {

// CallContext is what a built-in may use besides its arguments: currently a
// sink for warnings such as "Matrix is singular to working precision."
struct CallContext {
    std::vector<std::string>& warnings;
};

using BuiltinFn = std::function<Value(const std::vector<Value>& args, CallContext& context)>;

// Builtin describes one built-in function: its name, how many arguments it
// accepts, and the function itself.
struct Builtin {
    std::string name;
    std::size_t minArgs = 0;
    std::size_t maxArgs = 0;
    BuiltinFn fn;
};

// BuiltinRegistry maps names to built-ins. Argument counts are checked here,
// once, before any function runs, so each function can assume it got a valid
// number of arguments. Adding a built-in is one add() call plus its function.
class BuiltinRegistry {
public:
    // The registry with every standard MiniLab built-in.
    static const BuiltinRegistry& standard();

    void add(Builtin builtin);
    const Builtin* find(const std::string& name) const;

    // Checks the argument count, then runs the built-in. Throws ArgumentError
    // ("Too many input arguments for 'eye'.") on a bad count.
    Value call(const std::string& name, const std::vector<Value>& args,
               CallContext& context) const;

private:
    std::unordered_map<std::string, Builtin> entries_;
};

}  // namespace minilab
