#include "MiniLabSession.hpp"

#include <cmath>
#include <vector>

#include <nlohmann/json.hpp>

namespace minilab {

namespace {

// ordered_json keeps keys in insertion order, matching the documented layout.
using Json = nlohmann::ordered_json;

Json dataValue(double v) {
    if (std::isnan(v)) return "NaN";
    if (std::isinf(v)) return v > 0 ? "Inf" : "-Inf";
    return v;
}

Json plotValue(double v) {
    if (!std::isfinite(v)) return nullptr;
    return v;
}

Json plotArray(const std::vector<double>& values) {
    Json array = Json::array();
    for (double v : values) array.push_back(plotValue(v));
    return array;
}

// Matrix rows as nested arrays: [[1, 2], [3, 4]].
Json matrixRows(const Matrix<double>& m) {
    Json rows = Json::array();
    for (std::size_t i = 0; i < m.rows(); ++i) {
        Json row = Json::array();
        for (std::size_t j = 0; j < m.cols(); ++j) row.push_back(dataValue(m(i, j)));
        rows.push_back(std::move(row));
    }
    return rows;
}

}  // namespace

std::string MiniLabSession::evaluate(const std::string& source) {
    const Result result = interpreter_.evaluate(source);

    Json outputs = Json::array();
    for (const OutputEntry& entry : result.outputs) {
        outputs.push_back({{"kind", entry.kind}, {"name", entry.name}, {"text", entry.text}});
    }

    Json json;
    json["ok"] = result.ok;
    json["outputs"] = std::move(outputs);
    json["warnings"] = result.warnings;
    json["error"] = result.error ? Json(*result.error) : Json(nullptr);
    json["plot"] = result.plot ? Json{{"x", plotArray(result.plot->x)},
                                      {"y", plotArray(result.plot->y)}}
                               : Json(nullptr);
    return json.dump();
}

std::string MiniLabSession::variables() const {
    Json list = Json::array();
    for (const VariableInfo& info : interpreter_.variables()) {
        Json entry;
        entry["name"] = info.name;
        entry["rows"] = info.rows;
        entry["cols"] = info.cols;
        entry["preview"] = info.preview;
        if (info.data) entry["data"] = matrixRows(*info.data);
        list.push_back(std::move(entry));
    }
    return list.dump();
}

void MiniLabSession::clear() { interpreter_.clear(); }

}  // namespace minilab
