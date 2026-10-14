#pragma once

#include <string>

namespace minilab {

enum class TokenType {
    Number,
    Identifier,
    // Arithmetic operators
    Plus,       // +
    Minus,      // -
    Star,       // *
    Slash,      // /
    Backslash,  // '\'
    Caret,      // ^
    DotStar,    // .*
    DotSlash,   // ./
    DotCaret,   // .^
    Transpose,  // '
    // Punctuation
    Assign,     // =
    LParen,
    RParen,
    LBracket,
    RBracket,
    Comma,
    Semicolon,
    Colon,
    Newline,
    EndOfInput,
};

// A short, stable name for a token type ("Number", "DotStar", ...), used in
// test failure messages and debugging output.
const char* tokenTypeName(TokenType type);

// Token is one lexical unit of MiniLab source: its type, the exact source
// text, the parsed value for numbers, and the 1-based line and column where
// it starts. Commas the lexer inserts between matrix elements separated only
// by whitespace are flagged `implicit`.
struct Token {
    TokenType type = TokenType::EndOfInput;
    std::string text;
    double number = 0.0;
    int line = 1;
    int column = 1;
    bool implicit = false;
};

}  // namespace minilab
