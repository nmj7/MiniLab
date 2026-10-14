// Unit tests for the Lexer: number forms, operators, implicit commas inside
// brackets, transpose versus other quotes, comments, and token positions.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "minilab/Errors.hpp"
#include "minilab/Lexer.hpp"

using minilab::SyntaxError;
using minilab::Token;
using minilab::TokenType;
using minilab::tokenize;

namespace {

// Token types of `source` as a space-separated string, without the final
// EndOfInput. Implicit commas print as "ImplicitComma" so tests can tell
// them apart from typed ones.
std::string kinds(const std::string& source) {
    std::string out;
    for (const Token& t : tokenize(source)) {
        if (t.type == TokenType::EndOfInput) break;
        if (!out.empty()) out += ' ';
        out += t.implicit ? "ImplicitComma" : minilab::tokenTypeName(t.type);
    }
    return out;
}

double numberValue(const std::string& source) {
    const auto tokens = tokenize(source);
    EXPECT_EQ(tokens.size(), 2u) << source;
    EXPECT_EQ(tokens[0].type, TokenType::Number) << source;
    return tokens[0].number;
}

void expectSyntaxError(const std::string& source, const std::string& message, int line,
                       int column) {
    try {
        tokenize(source);
        FAIL() << "expected a SyntaxError for: " << source;
    } catch (const SyntaxError& e) {
        EXPECT_EQ(std::string(e.what()), message);
        EXPECT_EQ(e.line(), line);
        EXPECT_EQ(e.column(), column);
    }
}

}  // namespace

// ---- Numbers -------------------------------------------------------------------

TEST(LexerNumbers, AllForms) {
    EXPECT_DOUBLE_EQ(numberValue("42"), 42.0);
    EXPECT_DOUBLE_EQ(numberValue("3.25"), 3.25);
    EXPECT_DOUBLE_EQ(numberValue(".5"), 0.5);
    EXPECT_DOUBLE_EQ(numberValue("5."), 5.0);
    EXPECT_DOUBLE_EQ(numberValue("1e-3"), 1e-3);
    EXPECT_DOUBLE_EQ(numberValue("1E3"), 1000.0);
    EXPECT_DOUBLE_EQ(numberValue("2.5e+2"), 250.0);
    EXPECT_DOUBLE_EQ(numberValue(".5e1"), 5.0);
    EXPECT_DOUBLE_EQ(numberValue("007"), 7.0);
}

TEST(LexerNumbers, KeepsSourceText) {
    const auto tokens = tokenize("1.50e1");
    EXPECT_EQ(tokens[0].text, "1.50e1");
    EXPECT_DOUBLE_EQ(tokens[0].number, 15.0);
}

TEST(LexerNumbers, DotBeforeElementWiseOperatorIsNotADecimalPoint) {
    EXPECT_EQ(kinds("1.*2"), "Number DotStar Number");
    EXPECT_EQ(kinds("1./2"), "Number DotSlash Number");
    EXPECT_EQ(kinds("2.^3"), "Number DotCaret Number");
    EXPECT_EQ(tokenize("1.*2")[0].text, "1");
}

TEST(LexerNumbers, IncompleteExponentIsNotConsumed) {
    // "2e" is the number 2 followed by the identifier e (the parser rejects it).
    EXPECT_EQ(kinds("2e"), "Number Identifier");
    EXPECT_EQ(kinds("2e+x"), "Number Identifier Plus Identifier");
}

// ---- Identifiers and operators -------------------------------------------------

TEST(LexerOperators, EveryOperatorAndSeparator) {
    EXPECT_EQ(kinds("a + b - c * d / e \\ f ^ g"),
              "Identifier Plus Identifier Minus Identifier Star Identifier Slash Identifier "
              "Backslash Identifier Caret Identifier");
    EXPECT_EQ(kinds("a .* b ./ c .^ d"),
              "Identifier DotStar Identifier DotSlash Identifier DotCaret Identifier");
    EXPECT_EQ(kinds("x = (1:2), y; z\n"),
              "Identifier Assign LParen Number Colon Number RParen Comma Identifier Semicolon "
              "Identifier Newline");
    EXPECT_EQ(kinds("[]"), "LBracket RBracket");
}

TEST(LexerOperators, Identifiers) {
    const auto tokens = tokenize("x_1 Abc9");
    EXPECT_EQ(tokens[0].text, "x_1");
    EXPECT_EQ(tokens[1].text, "Abc9");
    EXPECT_EQ(tokens[2].type, TokenType::EndOfInput);
}

TEST(LexerOperators, EmptyInput) {
    EXPECT_EQ(kinds(""), "");
    EXPECT_EQ(kinds("   \t "), "");
}

// ---- Implicit commas inside brackets --------------------------------------------

TEST(LexerBrackets, WhitespaceSeparatesElements) {
    EXPECT_EQ(kinds("[1 2 3]"),
              "LBracket Number ImplicitComma Number ImplicitComma Number RBracket");
    EXPECT_EQ(kinds("[1, 2]"), "LBracket Number Comma Number RBracket");
    EXPECT_EQ(kinds("[1 ,2]"), "LBracket Number Comma Number RBracket");
    EXPECT_EQ(kinds("[ 1 ]"), "LBracket Number RBracket");
}

TEST(LexerBrackets, SignedElementVersusBinaryOperator) {
    EXPECT_EQ(kinds("[1 -2]"), "LBracket Number ImplicitComma Minus Number RBracket");
    EXPECT_EQ(kinds("[1 - 2]"), "LBracket Number Minus Number RBracket");
    EXPECT_EQ(kinds("[1-2]"), "LBracket Number Minus Number RBracket");
    EXPECT_EQ(kinds("[1- 2]"), "LBracket Number Minus Number RBracket");
    EXPECT_EQ(kinds("[a +b]"), "LBracket Identifier ImplicitComma Plus Identifier RBracket");
}

TEST(LexerBrackets, OutsideBracketsWhitespaceIsIgnored) {
    EXPECT_EQ(kinds("1 -2"), "Number Minus Number");
    EXPECT_EQ(kinds("a (1)"), "Identifier LParen Number RParen");
}

TEST(LexerBrackets, ParenthesesInsideBracketsSuspendSeparation) {
    EXPECT_EQ(kinds("[f(1 -2) 3]"),
              "LBracket Identifier LParen Number Minus Number RParen ImplicitComma Number "
              "RBracket");
    // A space before '(' makes it a new element, as in MATLAB.
    EXPECT_EQ(kinds("[a (1)]"), "LBracket Identifier ImplicitComma LParen Number RParen RBracket");
    EXPECT_EQ(kinds("[a(1)]"), "LBracket Identifier LParen Number RParen RBracket");
}

TEST(LexerBrackets, NestedBracketsAndTransposedElements) {
    EXPECT_EQ(kinds("[[1 2] [3]]"),
              "LBracket LBracket Number ImplicitComma Number RBracket ImplicitComma LBracket "
              "Number RBracket RBracket");
    EXPECT_EQ(kinds("[a' b']"),
              "LBracket Identifier Transpose ImplicitComma Identifier Transpose RBracket");
}

TEST(LexerBrackets, RowsSplitBySemicolonOrNewline) {
    EXPECT_EQ(kinds("[1 2; 3 4]"),
              "LBracket Number ImplicitComma Number Semicolon Number ImplicitComma Number "
              "RBracket");
    EXPECT_EQ(kinds("[1 2\n 3 4]"),
              "LBracket Number ImplicitComma Number Newline Number ImplicitComma Number "
              "RBracket");
}

TEST(LexerBrackets, NoCommaAroundOperatorsOrColon) {
    EXPECT_EQ(kinds("[1 : 3]"), "LBracket Number Colon Number RBracket");
    EXPECT_EQ(kinds("[1 * 2]"), "LBracket Number Star Number RBracket");
}

TEST(LexerBrackets, ImplicitCommaPosition) {
    const auto tokens = tokenize("[1  2]");
    ASSERT_TRUE(tokens[2].implicit);
    EXPECT_EQ(tokens[2].column, 5);  // where the next element starts
}

// ---- Transpose -------------------------------------------------------------------

TEST(LexerTranspose, AfterValueTokens) {
    EXPECT_EQ(kinds("A'"), "Identifier Transpose");
    EXPECT_EQ(kinds("2'"), "Number Transpose");
    EXPECT_EQ(kinds("(A)'"), "LParen Identifier RParen Transpose");
    EXPECT_EQ(kinds("[1 2]'"), "LBracket Number ImplicitComma Number RBracket Transpose");
    EXPECT_EQ(kinds("A''"), "Identifier Transpose Transpose");
    EXPECT_EQ(kinds("A' * A"), "Identifier Transpose Star Identifier");
}

TEST(LexerTranspose, QuoteElsewhereIsAnError) {
    expectSyntaxError("x = 'abc'", "Strings are not supported at line 1, column 5.", 1, 5);
    expectSyntaxError("'", "Strings are not supported at line 1, column 1.", 1, 1);
    expectSyntaxError("[1, 'a']", "Strings are not supported at line 1, column 5.", 1, 5);
}

// ---- Comments ---------------------------------------------------------------------

TEST(LexerComments, RunToEndOfLine) {
    EXPECT_EQ(kinds("x = 1 % set x"), "Identifier Assign Number");
    EXPECT_EQ(kinds("% only a comment"), "");
    EXPECT_EQ(kinds("a % c1\nb"), "Identifier Newline Identifier");
    EXPECT_EQ(kinds("x = 5 % it's fine"), "Identifier Assign Number");
}

TEST(LexerComments, InsideBrackets) {
    EXPECT_EQ(kinds("[1 2 % first row\n 3 4]"),
              "LBracket Number ImplicitComma Number Newline Number ImplicitComma Number "
              "RBracket");
}

// ---- Positions and errors ---------------------------------------------------------

TEST(LexerPositions, LineAndColumn) {
    const auto tokens = tokenize("a = 1\n  bb = 22");
    EXPECT_EQ(tokens[0].line, 1);
    EXPECT_EQ(tokens[0].column, 1);
    EXPECT_EQ(tokens[2].column, 5);
    EXPECT_EQ(tokens[3].type, TokenType::Newline);
    EXPECT_EQ(tokens[4].text, "bb");
    EXPECT_EQ(tokens[4].line, 2);
    EXPECT_EQ(tokens[4].column, 3);
    EXPECT_EQ(tokens[6].line, 2);
    EXPECT_EQ(tokens[6].column, 8);
    EXPECT_EQ(tokens.back().type, TokenType::EndOfInput);
}

TEST(LexerPositions, CarriageReturnsAreWhitespace) {
    EXPECT_EQ(kinds("a\r\nb"), "Identifier Newline Identifier");
}

TEST(LexerErrors, InvalidCharacters) {
    expectSyntaxError("x = 3 $ 4", "Invalid character '$' at line 1, column 7.", 1, 7);
    expectSyntaxError("a\n  #", "Invalid character '#' at line 2, column 3.", 2, 3);
    expectSyntaxError("_x", "Invalid character '_' at line 1, column 1.", 1, 1);
    expectSyntaxError("a.b", "Invalid character '.' at line 1, column 2.", 1, 2);
}
