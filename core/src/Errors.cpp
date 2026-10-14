#include "minilab/Errors.hpp"

namespace minilab {

MiniLabError::MiniLabError(const std::string& message, std::optional<int> line,
                           std::optional<int> column)
    : std::runtime_error(message), line_(line), column_(column) {}

}  // namespace minilab
