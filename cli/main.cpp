// Native command-line REPL for MiniLab. Reads one line at a time, runs it
// through the Interpreter facade, and prints the same text the browser shows.
//
// When input is piped rather than typed, each command is echoed after the
// ">> " prompt, so `minilab < session.m` prints a full transcript.
#include <cstdio>
#include <iostream>
#include <string>

#include <unistd.h>

#include "minilab/Interpreter.hpp"

namespace {

// Prints a result; plots cannot be drawn in a terminal, so a notice stands in.
void printResult(const minilab::Result& result) {
    std::cout << minilab::formatResult(result);
    if (result.plot) {
        std::cout << "Plot created with " << result.plot->x.size()
                  << " points. Plots are shown in the web workspace.\n";
    }
}

bool isBlank(const std::string& line) {
    return line.find_first_not_of(" \t\r") == std::string::npos;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--version") {
        std::cout << "minilab 0.1.0\n";
        return 0;
    }

    const bool interactive = isatty(fileno(stdin)) != 0;
    if (interactive) {
        std::cout << "MiniLab 0.1.0. Type exit or quit to leave.\n";
    }

    minilab::Interpreter interpreter;
    std::string line;
    while (true) {
        if (interactive) std::cout << ">> " << std::flush;
        if (!std::getline(std::cin, line)) break;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!interactive) std::cout << ">> " << line << '\n';

        if (isBlank(line)) continue;
        if (line == "exit" || line == "quit") break;
        printResult(interpreter.evaluate(line));
    }
    if (interactive) std::cout << '\n';
    return 0;
}
