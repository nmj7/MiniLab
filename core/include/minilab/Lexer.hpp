#pragma once

#include <string>
#include <vector>

#include "minilab/Token.hpp"

namespace minilab {

// Lexer turns MiniLab source text into a flat list of tokens ending with
// EndOfInput. It handles the two context-sensitive parts of MATLAB syntax so
// the parser does not have to:
//
//  * Inside [ ], whitespace separates elements. When whitespace sits between
//    a token that can end a value and one that can start a value, the lexer
//    inserts an implicit comma. A '+' or '-' starts a value only when it is
//    preceded by whitespace and directly followed by its operand, so
//    [1 -2] is two elements while [1 - 2] and [1-2] are one.
//  * A quote is a transpose when the previous token ends a value (a number,
//    identifier, ')', ']' or another transpose). Strings are not supported,
//    so any other quote is a syntax error.
//
// '%' starts a comment that runs to the end of the line.
class Lexer {
public:
    explicit Lexer(std::string source);

    // Throws SyntaxError on characters that cannot start any token.
    std::vector<Token> tokenize();

private:
    bool atEnd() const;
    char peek(std::size_t ahead = 0) const;
    char advance();

    // Skips spaces, tabs, carriage returns and comments, but not newlines.
    // Returns true if anything was skipped.
    bool skipWhitespaceAndComments();

    bool insideBrackets() const;
    bool previousEndsValue() const;
    bool currentStartsValue() const;

    void lexNumber();
    void lexIdentifier();
    void lexOperator();

    void addToken(TokenType type, std::string text, int line, int column);
    [[noreturn]] void fail(const std::string& what, int line, int column) const;

    std::string source_;
    std::size_t pos_ = 0;
    int line_ = 1;
    int column_ = 1;
    std::vector<Token> tokens_;
    std::vector<char> groupStack_;  // open '[' and '(' in nesting order
};

// Convenience wrapper: Lexer(source).tokenize().
std::vector<Token> tokenize(const std::string& source);

}  // namespace minilab
