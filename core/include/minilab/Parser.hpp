#pragma once

#include <string>
#include <vector>

#include "minilab/Ast.hpp"
#include "minilab/Token.hpp"

namespace minilab {

// Parser is a hand-written recursive descent parser that turns the lexer's
// tokens into a Program. There is one method per grammar rule, from lowest
// to highest precedence:
//
//   program        := statement { (NEWLINE | ';' | ',') statement }
//   statement      := IDENT '=' expression
//                   | IDENT '(' args ')' '=' expression
//                   | expression
//   expression     := range
//   range          := additive [ ':' additive [ ':' additive ] ]
//   additive       := multiplicative { ('+' | '-') multiplicative }
//   multiplicative := unary { ('*' | '/' | '.*' | './' | '\') unary }
//   unary          := ('-' | '+') unary | power
//   power          := postfix { ('^' | '.^') exponent | "'" }
//   exponent       := ('-' | '+') exponent | callOrPrimary
//   postfix        := callOrPrimary { "'" }
//   callOrPrimary  := IDENT '(' args ')' | primary
//   primary        := NUMBER | IDENT | '(' expression ')' | matrix
//   matrix         := '[' [ row { (';' | NEWLINE) row } ] ']'
//   row            := expression { ',' expression }
//   args           := [ arg { ',' arg } ],  arg := ':' | expression
//
// Power is left-associative and shares its level with transpose, as in
// MATLAB, so 2^3^2 is 64 and -2^2 is -4 (see DECISIONS.md). Commas between
// whitespace-separated matrix elements are inserted by the lexer.
//
// Any token the grammar does not allow raises a SyntaxError such as
// "Unexpected ']' at line 1, column 8."
class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    Program parseProgram();

private:
    StmtPtr parseStatement();
    bool atIndexAssignment() const;
    ExprPtr parseExpression();
    ExprPtr parseRange();
    ExprPtr parseAdditive();
    ExprPtr parseMultiplicative();
    ExprPtr parseUnary();
    ExprPtr parsePower();
    ExprPtr parseExponent();
    ExprPtr parsePostfix();
    ExprPtr parseCallOrPrimary();
    ExprPtr parsePrimary();
    ExprPtr parseMatrix();
    MatrixExpr::Row parseRow();
    std::vector<ExprPtr> parseArgs();

    const Token& current() const;
    const Token& peekAhead(std::size_t offset) const;
    bool check(TokenType type) const;
    bool match(TokenType type);
    const Token& advance();
    const Token& expect(TokenType type);
    [[noreturn]] void unexpected(const Token& token) const;

    std::vector<Token> tokens_;
    std::size_t pos_ = 0;
};

// Convenience wrapper: tokenizes and parses `source`.
Program parse(const std::string& source);

}  // namespace minilab
