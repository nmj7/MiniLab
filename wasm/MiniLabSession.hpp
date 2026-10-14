#pragma once

#include <string>

#include "minilab/Interpreter.hpp"

namespace minilab {

// MiniLabSession is the browser-facing wrapper around one Interpreter. Every
// method returns a JSON string, which keeps the WebAssembly boundary to a
// single, easily typed value. It has no Emscripten dependency, so the JSON it
// produces is unit-tested natively; wasm/bindings.cpp only exposes it.
//
// evaluate() returns
//   {"ok": true, "outputs": [{"kind", "name", "text"}], "warnings": [...],
//    "error": null | "Error: ...", "plot": null | {"x": [...], "y": [...]}}
// variables() returns
//   [{"name", "rows", "cols", "preview", "data"?: [[row], [row]]}]
// where "data" appears only for matrices of at most 100 elements.
//
// JSON has no Inf or NaN. In "data", non-finite values are written as the
// strings "Inf", "-Inf" and "NaN" so the workspace can show them; in plot
// arrays they become null, which charting libraries draw as a gap.
class MiniLabSession {
public:
    std::string evaluate(const std::string& source);
    std::string variables() const;
    void clear();

private:
    Interpreter interpreter_;
};

}  // namespace minilab
