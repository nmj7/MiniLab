// Golden test runner. Each case in tests/golden is a pair of files: name.m
// (input, with the source of its expected values in a comment at the top)
// and name.out (expected display text). Every line of the .m file runs as a
// separate command in one session, as if typed into the CLI, and the
// concatenated output must match the .out file exactly.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "minilab/Interpreter.hpp"

namespace fs = std::filesystem;

namespace {

const fs::path kGoldenDir = MINILAB_GOLDEN_DIR;

std::vector<std::string> goldenCases() {
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(kGoldenDir)) {
        if (entry.path().extension() == ".m") names.push_back(entry.path().stem().string());
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream contents;
    contents << in.rdbuf();
    return contents.str();
}

class GoldenTest : public ::testing::TestWithParam<std::string> {};

}  // namespace

TEST_P(GoldenTest, MatchesExpectedOutput) {
    const fs::path input = kGoldenDir / (GetParam() + ".m");
    const fs::path expected = kGoldenDir / (GetParam() + ".out");
    ASSERT_TRUE(fs::exists(expected)) << "missing " << expected;

    minilab::Interpreter interp;
    std::istringstream lines(readFile(input));
    std::string line;
    std::string actual;
    while (std::getline(lines, line)) actual += minilab::formatResult(interp.evaluate(line));

    EXPECT_EQ(actual, readFile(expected)) << "golden case " << GetParam();
}

INSTANTIATE_TEST_SUITE_P(Golden, GoldenTest, ::testing::ValuesIn(goldenCases()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                             return info.param;
                         });

TEST(GoldenSuite, HasAtLeastTwentyFiveCases) { EXPECT_GE(goldenCases().size(), 25u); }
