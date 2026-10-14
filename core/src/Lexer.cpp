#include "minilab/Lexer.hpp"

#include <cctype>
#include <cstdlib>
#include <utility>

#include "minilab/Errors.hpp"

namespace minilab {

namespace {

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isIdentChar(char c) { return isDigit(c) || isAlpha(c) || c == '_'; }
bool isBlank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

}  // namespace

const char* tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::Number: return "Number";
        case TokenType::Identifier: return "Identifier";
        case TokenType::Plus: return "Plus";
        case TokenType::Minus: return "Minus";
        case TokenType::Star: return "Star";
        case TokenType::Slash: return "Slash";
        case TokenType::Backslash: return "Backslash";
        case TokenType::Caret: return "Caret";
        case TokenType::DotStar: return "DotStar";
        case TokenType::DotSlash: return "DotSlash";
        case TokenType::DotCaret: return "DotCaret";
        case TokenType::Transpose: return "Transpose";
        case TokenType::Assign: return "Assign";
        case TokenType::LParen: return "LParen";
        case TokenType::RParen: return "RParen";
        case TokenType::LBracket: return "LBracket";
        case TokenType::RBracket: return "RBracket";
        case TokenType::Comma: return "Comma";
        case TokenType::Semicolon: return "Semicolon";
        case TokenType::Colon: return "Colon";
        case TokenType::Newline: return "Newline";
        case TokenType::EndOfInput: return "EndOfInput";
    }
    return "Unknown";
}

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

std::vector<Token> Lexer::tokenize() {
    tokens_.clear();
    groupStack_.clear();
    pos_ = 0;
    line_ = 1;
    column_ = 1;

    while (true) {
        const bool sawWhitespace = skipWhitespaceAndComments();
        if (atEnd()) {
            addToken(TokenType::EndOfInput, "", line_, column_);
            break;
        }
        if (sawWhitespace && insideBrackets() && previousEndsValue() && currentStartsValue()) {
            addToken(TokenType::Comma, ",", line_, column_);
            tokens_.back().implicit = true;
        }

        const char c = peek();
        if (isDigit(c) || (c == '.' && isDigit(peek(1)))) {
            lexNumber();
        } else if (isAlpha(c)) {
            lexIdentifier();
        } else {
            lexOperator();
        }
    }
    return std::move(tokens_);
}

bool Lexer::atEnd() const { return pos_ >= source_.size(); }

char Lexer::peek(std::size_t ahead) const {
    return pos_ + ahead < source_.size() ? source_[pos_ + ahead] : '\0';
}

char Lexer::advance() {
    const char c = source_[pos_++];
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else {
        ++column_;
    }
    return c;
}

bool Lexer::skipWhitespaceAndComments() {
    bool skipped = false;
    while (!atEnd()) {
        if (isBlank(peek())) {
            advance();
        } else if (peek() == '%') {
            while (!atEnd() && peek() != '\n') advance();
        } else {
            break;
        }
        skipped = true;
    }
    return skipped;
}

bool Lexer::insideBrackets() const {
    return !groupStack_.empty() && groupStack_.back() == '[';
}

bool Lexer::previousEndsValue() const {
    if (tokens_.empty()) return false;
    switch (tokens_.back().type) {
        case TokenType::Number:
        case TokenType::Identifier:
        case TokenType::RParen:
        case TokenType::RBracket:
        case TokenType::Transpose:
            return true;
        default:
            return false;
    }
}

bool Lexer::currentStartsValue() const {
    const char c = peek();
    if (isDigit(c) || isAlpha(c) || c == '(' || c == '[') return true;
    if (c == '.' && isDigit(peek(1))) return true;
    if (c == '+' || c == '-') {
        // A sign glued to its operand, as in [1 -2], starts a new element.
        const char next = peek(1);
        return next != '\0' && !isBlank(next) && next != '\n' && next != '%';
    }
    return false;
}

void Lexer::lexNumber() {
    const std::size_t start = pos_;
    const int line = line_;
    const int column = column_;

    while (isDigit(peek())) advance();
    // "1.*2" is 1 .* 2, so a dot that begins an element-wise operator is not
    // part of the number.
    if (peek() == '.' && peek(1) != '*' && peek(1) != '/' && peek(1) != '^') {
        advance();
        while (isDigit(peek())) advance();
    }
    if (peek() == 'e' || peek() == 'E') {
        const bool signedExponent = (peek(1) == '+' || peek(1) == '-') && isDigit(peek(2));
        if (isDigit(peek(1)) || signedExponent) {
            advance();
            if (signedExponent) advance();
            while (isDigit(peek())) advance();
        }
    }

    std::string text = source_.substr(start, pos_ - start);
    addToken(TokenType::Number, text, line, column);
    tokens_.back().number = std::strtod(text.c_str(), nullptr);
}

void Lexer::lexIdentifier() {
    const std::size_t start = pos_;
    const int line = line_;
    const int column = column_;
    while (isIdentChar(peek())) advance();
    addToken(TokenType::Identifier, source_.substr(start, pos_ - start), line, column);
}

void Lexer::lexOperator() {
    const int line = line_;
    const int column = column_;
    const char c = peek();

    auto single = [&](TokenType type) {
        advance();
        addToken(type, std::string(1, c), line, column);
    };

    switch (c) {
        case '+': single(TokenType::Plus); return;
        case '-': single(TokenType::Minus); return;
        case '*': single(TokenType::Star); return;
        case '/': single(TokenType::Slash); return;
        case '\\': single(TokenType::Backslash); return;
        case '^': single(TokenType::Caret); return;
        case '=': single(TokenType::Assign); return;
        case ',': single(TokenType::Comma); return;
        case ';': single(TokenType::Semicolon); return;
        case ':': single(TokenType::Colon); return;
        case '\n': single(TokenType::Newline); return;
        case '(':
            groupStack_.push_back('(');
            single(TokenType::LParen);
            return;
        case '[':
            groupStack_.push_back('[');
            single(TokenType::LBracket);
            return;
        case ')':
            if (!groupStack_.empty()) groupStack_.pop_back();
            single(TokenType::RParen);
            return;
        case ']':
            if (!groupStack_.empty()) groupStack_.pop_back();
            single(TokenType::RBracket);
            return;
        case '\'':
            if (!previousEndsValue()) fail("Strings are not supported", line, column);
            single(TokenType::Transpose);
            return;
        case '.': {
            const char next = peek(1);
            TokenType type;
            if (next == '*') {
                type = TokenType::DotStar;
            } else if (next == '/') {
                type = TokenType::DotSlash;
            } else if (next == '^') {
                type = TokenType::DotCaret;
            } else {
                break;
            }
            advance();
            advance();
            addToken(type, std::string{'.', next}, line, column);
            return;
        }
        default:
            break;
    }
    fail(std::string("Invalid character '") + c + "'", line, column);
}

void Lexer::addToken(TokenType type, std::string text, int line, int column) {
    Token token;
    token.type = type;
    token.text = std::move(text);
    token.line = line;
    token.column = column;
    tokens_.push_back(std::move(token));
}

void Lexer::fail(const std::string& what, int line, int column) const {
    throw SyntaxError(what + " at line " + std::to_string(line) + ", column " +
                          std::to_string(column) + ".",
                      line, column);
}

std::vector<Token> tokenize(const std::string& source) {
    return Lexer(source).tokenize();
}

}  // namespace minilab
