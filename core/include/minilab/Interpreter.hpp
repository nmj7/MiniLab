#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "minilab/Evaluator.hpp"

namespace minilab {

// One piece of display text. `kind` is "value" for a shown variable, with
// `name` the variable it belongs to ("ans" for unnamed results), or "text"
// for output printed by a built-in such as who.
struct OutputEntry {
    std::string kind;
    std::string name;
    std::string text;
};

// The outcome of evaluating one chunk of source. Statements run in order
// until one fails; outputs from the statements before it are kept. `error`
// and each warning hold the full display text, e.g. "Error: ...". `plot`
// holds the data of the last plot() call, if any.
struct Result {
    bool ok = true;
    std::vector<OutputEntry> outputs;
    std::optional<std::string> error;
    std::vector<std::string> warnings;
    std::optional<PlotData> plot;
};

// A workspace row: a variable's name, shape and a short preview. `data` holds
// the full matrix only when it has at most kVariableDataLimit elements, so
// listing a workspace with large matrices stays cheap.
struct VariableInfo {
    std::string name;
    std::size_t rows = 0;
    std::size_t cols = 0;
    std::string preview;
    std::optional<Matrix<double>> data;
};

constexpr std::size_t kVariableDataLimit = 100;

// Every line of a Result as the CLI prints it: warnings, then outputs, then
// the error, each followed by a newline. Plot data is not included.
std::string formatResult(const Result& result);

// Interpreter is the single entry point to the MiniLab core, used by both the
// native CLI and the WebAssembly bindings. It runs source text through the
// lexer, parser, evaluator and formatter, and never lets an error escape:
// failures come back in Result.
class Interpreter {
public:
    Result evaluate(const std::string& source);
    std::vector<VariableInfo> variables() const;
    void clear();

private:
    Evaluator evaluator_;
};

}  // namespace minilab
