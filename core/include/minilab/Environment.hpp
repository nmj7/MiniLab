#pragma once

#include <map>
#include <string>

#include "minilab/Value.hpp"

namespace minilab {

// Environment is the variable table of one session: a map from name to
// Value, kept sorted by name so workspace listings are stable. `ans` is an
// ordinary entry. It is a plain value type, so the evaluator can snapshot it
// before a statement and restore it if the statement fails.
class Environment {
public:
    // The variable's value, or nullptr if no variable has that name.
    const Value* find(const std::string& name) const {
        const auto it = variables_.find(name);
        return it == variables_.end() ? nullptr : &it->second;
    }

    bool has(const std::string& name) const { return variables_.count(name) > 0; }
    void set(const std::string& name, Value value) { variables_[name] = std::move(value); }
    bool remove(const std::string& name) { return variables_.erase(name) > 0; }
    void clear() { variables_.clear(); }

    const std::map<std::string, Value>& variables() const { return variables_; }

private:
    std::map<std::string, Value> variables_;
};

}  // namespace minilab
