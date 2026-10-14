#include "minilab/Interpreter.hpp"

#include <exception>
#include <new>

#include "minilab/Errors.hpp"
#include "minilab/Formatter.hpp"
#include "minilab/Parser.hpp"

namespace minilab {

Result Interpreter::evaluate(const std::string& source) {
    Result result;
    auto fail = [&result](const std::string& message) {
        result.ok = false;
        result.error = Formatter::formatError(message);
    };
    auto collectWarnings = [&] {
        for (const std::string& w : evaluator_.takeWarnings()) {
            result.warnings.push_back(Formatter::formatWarning(w));
        }
    };

    Program program;
    try {
        program = parse(source);
    } catch (const MiniLabError& e) {
        fail(e.what());
        return result;
    }

    for (const StmtPtr& stmt : program.statements) {
        try {
            const auto display = evaluator_.execute(*stmt);
            collectWarnings();
            if (display) {
                result.outputs.push_back(
                    {"value", display->name,
                     Formatter::formatNamed(display->name, display->value.matrix())});
            }
        } catch (const MiniLabError& e) {
            collectWarnings();
            fail(e.what());
            break;
        } catch (const std::bad_alloc&) {
            collectWarnings();
            fail("Out of memory. The result is too large.");
            break;
        } catch (const std::exception& e) {
            collectWarnings();
            fail(e.what());
            break;
        }
    }
    return result;
}

std::vector<VariableInfo> Interpreter::variables() const {
    std::vector<VariableInfo> infos;
    for (const auto& [name, value] : evaluator_.environment().variables()) {
        const Matrix<double>& m = value.matrix();
        infos.push_back({name, m.rows(), m.cols(), Formatter::preview(m)});
    }
    return infos;
}

void Interpreter::clear() { evaluator_.environment().clear(); }

}  // namespace minilab
