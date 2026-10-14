// Native entry point for MiniLab. Milestone 1 ships only the matrix engine,
// so this prints a version banner; the REPL arrives with the evaluator.
#include <iostream>
#include <string>

#include "minilab/Matrix.hpp"

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--version") {
        std::cout << "minilab 0.1.0\n";
        return 0;
    }
    const auto a = minilab::Matrix<double>{{1, 2}, {3, 4}};
    std::cout << "MiniLab 0.1.0 (matrix engine only; interpreter not built yet)\n"
              << "det([1 2; 3 4]) = " << a.determinant() << "\n";
    return 0;
}
