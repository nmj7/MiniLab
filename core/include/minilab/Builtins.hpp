#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "minilab/Environment.hpp"
#include "minilab/Value.hpp"

namespace minilab {

// Data for one line chart produced by plot(x, y).
struct PlotData {
    std::vector<double> x;
    std::vector<double> y;
};

// CallContext gives a built-in access to session state beyond its
// arguments: the variable table (clear, who), sinks for warnings and text
// output, the latest plot, and the session's random number generator.
struct CallContext {
    Environment& env;
    std::vector<std::string>& warnings;
    std::vector<std::string>& messages;
    std::optional<PlotData>& plot;
    std::mt19937_64& rng;
};

// A built-in returns a Value, or nothing for commands like clear and plot.
using BuiltinFn =
    std::function<std::optional<Value>(const std::vector<Value>& args, CallContext& context)>;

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
    std::size_t size() const { return entries_.size(); }

    // Checks the argument count, then runs the built-in. Throws ArgumentError
    // ("Too many input arguments for 'eye'.") on a bad count.
    std::optional<Value> call(const std::string& name, const std::vector<Value>& args,
                              CallContext& context) const;

private:
    std::unordered_map<std::string, Builtin> entries_;
};

// The seed every session starts with, so rand is reproducible by default.
constexpr std::uint64_t kDefaultRandomSeed = 0;

}  // namespace minilab
