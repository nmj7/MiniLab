// Unit tests for MiniLabSession, the JSON API behind the WebAssembly bridge.
// They run natively, so the exact JSON the browser receives is checked
// without needing Emscripten.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "MiniLabSession.hpp"

using minilab::MiniLabSession;
using Json = nlohmann::json;

TEST(Session, EvaluateMatchesSpecLayout) {
    MiniLabSession session;
    const std::string raw = session.evaluate("A = [1 2; 3 4]");
    EXPECT_EQ(raw,
              R"({"ok":true,"outputs":[{"kind":"value","name":"A","text":"A =\n     1     2\n     3     4"}],)"
              R"("warnings":[],"error":null,"plot":null})");
}

TEST(Session, VariablesMatchSpecLayout) {
    MiniLabSession session;
    session.evaluate("A = [1 2; 3 4];");
    const Json vars = Json::parse(session.variables());
    ASSERT_EQ(vars.size(), 1u);
    EXPECT_EQ(vars[0]["name"], "A");
    EXPECT_EQ(vars[0]["rows"], 2);
    EXPECT_EQ(vars[0]["cols"], 2);
    EXPECT_EQ(vars[0]["preview"], "[1 2; 3 4]");
    EXPECT_EQ(vars[0]["data"], Json::parse("[[1, 2], [3, 4]]"));
}

TEST(Session, ErrorsComeBackAsJson) {
    MiniLabSession session;
    const Json r = Json::parse(session.evaluate("xx"));
    EXPECT_EQ(r["ok"], false);
    EXPECT_EQ(r["error"], "Error: Unrecognized function or variable 'xx'.");
    EXPECT_TRUE(r["outputs"].empty());
    EXPECT_TRUE(r["plot"].is_null());
}

TEST(Session, WarningsAndTextOutputs) {
    MiniLabSession session;
    const Json r = Json::parse(session.evaluate("X = inv([1 2; 2 4]); who"));
    EXPECT_EQ(r["ok"], true);
    EXPECT_EQ(r["warnings"], Json::parse(R"(["Warning: Matrix is singular to working precision."])"));
    ASSERT_EQ(r["outputs"].size(), 1u);
    EXPECT_EQ(r["outputs"][0]["kind"], "text");
    EXPECT_EQ(r["outputs"][0]["text"], "Your variables are:\nX");
}

TEST(Session, NonFiniteValuesAreEncoded) {
    MiniLabSession session;
    session.evaluate("v = [1 Inf -Inf NaN];");
    const Json vars = Json::parse(session.variables());
    EXPECT_EQ(vars[0]["data"], Json::parse(R"([[1, "Inf", "-Inf", "NaN"]])"));
}

TEST(Session, PlotData) {
    MiniLabSession session;
    const Json r = Json::parse(session.evaluate("plot([1 2 3], [4 NaN 6])"));
    EXPECT_EQ(r["plot"]["x"], Json::parse("[1, 2, 3]"));
    EXPECT_EQ(r["plot"]["y"], Json::parse("[4, null, 6]"));  // gaps for non-finite points
}

TEST(Session, DataOnlyForSmallMatrices) {
    MiniLabSession session;
    session.evaluate("small = zeros(10, 10); big = zeros(10, 11);");
    const Json vars = Json::parse(session.variables());
    ASSERT_EQ(vars.size(), 2u);
    EXPECT_EQ(vars[0]["name"], "big");
    EXPECT_FALSE(vars[0].contains("data"));
    EXPECT_EQ(vars[0]["preview"], "10x11 double");
    EXPECT_EQ(vars[1]["name"], "small");
    EXPECT_EQ(vars[1]["data"].size(), 10u);
}

TEST(Session, EmptyMatrixData) {
    MiniLabSession session;
    session.evaluate("E = [];");
    const Json vars = Json::parse(session.variables());
    EXPECT_EQ(vars[0]["rows"], 0);
    EXPECT_EQ(vars[0]["data"], Json::array());
}

TEST(Session, Clear) {
    MiniLabSession session;
    session.evaluate("a = 1;");
    session.clear();
    EXPECT_EQ(session.variables(), "[]");
}

TEST(Session, SpecialCharactersAreEscaped) {
    MiniLabSession session;
    const std::string raw = session.evaluate("x = 'q'");
    const Json r = Json::parse(raw);  // must still be valid JSON
    EXPECT_EQ(r["error"], "Error: Strings are not supported at line 1, column 5.");
}
