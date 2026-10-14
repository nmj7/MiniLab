// Embind exports for the browser: one class, MiniLabSession, whose methods
// take and return strings (JSON for results). In JavaScript:
//
//   import createMiniLab from "./minilab.js";
//   const module = await createMiniLab();
//   const session = new module.MiniLabSession();
//   const result = JSON.parse(session.evaluate("A = [1 2; 3 4]"));
//   session.delete();  // frees the C++ object
#include <emscripten/bind.h>

#include "MiniLabSession.hpp"

EMSCRIPTEN_BINDINGS(minilab) {
    emscripten::class_<minilab::MiniLabSession>("MiniLabSession")
        .constructor<>()
        .function("evaluate", &minilab::MiniLabSession::evaluate)
        .function("variables", &minilab::MiniLabSession::variables)
        .function("clear", &minilab::MiniLabSession::clear);
}
