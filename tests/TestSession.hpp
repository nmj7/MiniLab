#pragma once

// TestSession wraps an Evaluator for unit tests: run source, then read
// variables back as matrices. Errors propagate as exceptions so tests can
// check their type and message.
#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "minilab/Evaluator.hpp"
#include "minilab/Parser.hpp"

namespace minilab::testing {

class TestSession {
public:
    // Executes every statement in `source`; returns the last display, if any.
    std::optional<Evaluator::Display> exec(const std::string& source) {
        const Program program = parse(source);
        std::optional<Evaluator::Display> last;
        for (const StmtPtr& stmt : program.statements) last = evaluator.execute(*stmt);
        return last;
    }

    Matrix<double> var(const std::string& name) {
        const Value* value = evaluator.environment().find(name);
        if (!value) {
            ADD_FAILURE() << "no variable named " << name;
            return Matrix<double>();
        }
        return value->matrix();
    }

    // The value of one expression, read back through `ans`.
    Matrix<double> eval(const std::string& expr) {
        exec("ans = " + expr + ";");
        return var("ans");
    }

    // The message of the MiniLabError that `source` raises, or "" if none.
    std::string errorOf(const std::string& source) {
        try {
            exec(source);
        } catch (const MiniLabError& e) {
            return e.what();
        }
        return "";
    }

    Evaluator evaluator;
};

inline void expectNear(const Matrix<double>& actual, const Matrix<double>& expected,
                       double tol = 1e-12) {
    ASSERT_EQ(actual.shapeString(), expected.shapeString());
    for (std::size_t i = 0; i < actual.rows(); ++i) {
        for (std::size_t j = 0; j < actual.cols(); ++j) {
            EXPECT_NEAR(actual(i, j), expected(i, j), tol) << "at (" << i << "," << j << ")";
        }
    }
}

}  // namespace minilab::testing
