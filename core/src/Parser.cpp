#include "minilab/Parser.hpp"

#include <utility>

#include "minilab/Errors.hpp"
#include "minilab/Lexer.hpp"

namespace minilab {

namespace {

bool isStatementSeparator(TokenType type) {
    return type == TokenType::Comma || type == TokenType::Semicolon ||
           type == TokenType::Newline;
}

}  // namespace

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {
    if (tokens_.empty() || tokens_.back().type != TokenType::EndOfInput) {
        Token end;
        end.type = TokenType::EndOfInput;
        if (!tokens_.empty()) {
            end.line = tokens_.back().line;
            end.column = tokens_.back().column + static_cast<int>(tokens_.back().text.size());
        }
        tokens_.push_back(end);
    }
}

// program := statement { (NEWLINE | ';' | ',') statement }
// Empty statements (blank lines, ";;") are skipped. A ';' after a statement
// suppresses its output.
Program Parser::parseProgram() {
    Program program;
    while (!check(TokenType::EndOfInput)) {
        if (isStatementSeparator(current().type)) {
            advance();
            continue;
        }
        StmtPtr stmt = parseStatement();
        if (match(TokenType::Semicolon)) {
            stmt->setSuppressOutput(true);
        } else if (check(TokenType::Comma) || check(TokenType::Newline)) {
            advance();
        } else if (!check(TokenType::EndOfInput)) {
            unexpected(current());
        }
        program.statements.push_back(std::move(stmt));
    }
    return program;
}

// statement := IDENT '=' expression | IDENT '(' args ')' '=' expression | expression
StmtPtr Parser::parseStatement() {
    const Token& start = current();
    if (check(TokenType::Identifier) && peekAhead(1).type == TokenType::Assign) {
        std::string name = advance().text;
        advance();  // '='
        return std::make_unique<AssignStmt>(std::move(name), parseExpression(), start.line,
                                            start.column);
    }
    if (atIndexAssignment()) {
        std::string name = advance().text;
        advance();  // '('
        std::vector<ExprPtr> indices = parseArgs();
        expect(TokenType::Assign);
        return std::make_unique<IndexAssignStmt>(std::move(name), std::move(indices),
                                                 parseExpression(), start.line, start.column);
    }
    return std::make_unique<ExprStmt>(parseExpression(), start.line, start.column);
}

// True when the tokens ahead read IDENT '(' ... ')' '=', found by scanning to
// the matching parenthesis without building any nodes.
bool Parser::atIndexAssignment() const {
    if (!check(TokenType::Identifier) || peekAhead(1).type != TokenType::LParen) return false;
    int depth = 0;
    for (std::size_t i = pos_ + 1; i < tokens_.size(); ++i) {
        switch (tokens_[i].type) {
            case TokenType::LParen:
            case TokenType::LBracket:
                ++depth;
                break;
            case TokenType::RParen:
            case TokenType::RBracket:
                if (--depth == 0) {
                    return i + 1 < tokens_.size() && tokens_[i + 1].type == TokenType::Assign;
                }
                break;
            case TokenType::EndOfInput:
                return false;
            default:
                break;
        }
    }
    return false;
}

ExprPtr Parser::parseExpression() { return parseRange(); }

// range := additive [ ':' additive [ ':' additive ] ]
// With three parts the middle one is the step: start:step:stop.
ExprPtr Parser::parseRange() {
    const Token& start = current();
    ExprPtr first = parseAdditive();
    if (!match(TokenType::Colon)) return first;
    ExprPtr second = parseAdditive();
    if (!match(TokenType::Colon)) {
        return std::make_unique<RangeExpr>(std::move(first), nullptr, std::move(second),
                                           start.line, start.column);
    }
    ExprPtr third = parseAdditive();
    return std::make_unique<RangeExpr>(std::move(first), std::move(second), std::move(third),
                                       start.line, start.column);
}

// additive := multiplicative { ('+' | '-') multiplicative }
ExprPtr Parser::parseAdditive() {
    ExprPtr expr = parseMultiplicative();
    while (check(TokenType::Plus) || check(TokenType::Minus)) {
        const Token& op = advance();
        const BinaryOp kind = op.type == TokenType::Plus ? BinaryOp::Add : BinaryOp::Subtract;
        expr = std::make_unique<BinaryExpr>(kind, std::move(expr), parseMultiplicative(), op.line,
                                            op.column);
    }
    return expr;
}

// multiplicative := unary { ('*' | '/' | '.*' | './' | '\') unary }
ExprPtr Parser::parseMultiplicative() {
    ExprPtr expr = parseUnary();
    while (true) {
        BinaryOp kind;
        switch (current().type) {
            case TokenType::Star: kind = BinaryOp::MatMul; break;
            case TokenType::Slash: kind = BinaryOp::Divide; break;
            case TokenType::DotStar: kind = BinaryOp::ElemMul; break;
            case TokenType::DotSlash: kind = BinaryOp::ElemDiv; break;
            case TokenType::Backslash: kind = BinaryOp::LeftDivide; break;
            default: return expr;
        }
        const Token& op = advance();
        expr = std::make_unique<BinaryExpr>(kind, std::move(expr), parseUnary(), op.line,
                                            op.column);
    }
}

// unary := ('-' | '+') unary | power
ExprPtr Parser::parseUnary() {
    if (check(TokenType::Minus) || check(TokenType::Plus)) {
        const Token& op = advance();
        const UnaryOp kind = op.type == TokenType::Minus ? UnaryOp::Negate : UnaryOp::Plus;
        return std::make_unique<UnaryExpr>(kind, parseUnary(), op.line, op.column);
    }
    return parsePower();
}

// power := postfix { ('^' | '.^') exponent | "'" }
// The loop makes ^ left-associative and lets a transpose after an exponent
// apply to the whole power: 2^3^2 is (2^3)^2 and A^2' is (A^2)'.
ExprPtr Parser::parsePower() {
    ExprPtr expr = parsePostfix();
    while (true) {
        if (check(TokenType::Caret) || check(TokenType::DotCaret)) {
            const Token& op = advance();
            const BinaryOp kind =
                op.type == TokenType::Caret ? BinaryOp::Power : BinaryOp::ElemPow;
            expr = std::make_unique<BinaryExpr>(kind, std::move(expr), parseExponent(), op.line,
                                                op.column);
        } else if (check(TokenType::Transpose)) {
            const Token& op = advance();
            expr = std::make_unique<PostfixTransposeExpr>(std::move(expr), op.line, op.column);
        } else {
            return expr;
        }
    }
}

// exponent := ('-' | '+') exponent | callOrPrimary
// A sign right after ^ binds only to the next operand, so 2^-1 is 0.5.
ExprPtr Parser::parseExponent() {
    if (check(TokenType::Minus) || check(TokenType::Plus)) {
        const Token& op = advance();
        const UnaryOp kind = op.type == TokenType::Minus ? UnaryOp::Negate : UnaryOp::Plus;
        return std::make_unique<UnaryExpr>(kind, parseExponent(), op.line, op.column);
    }
    return parseCallOrPrimary();
}

// postfix := callOrPrimary { "'" }
ExprPtr Parser::parsePostfix() {
    ExprPtr expr = parseCallOrPrimary();
    while (check(TokenType::Transpose)) {
        const Token& op = advance();
        expr = std::make_unique<PostfixTransposeExpr>(std::move(expr), op.line, op.column);
    }
    return expr;
}

// callOrPrimary := IDENT '(' args ')' | primary
// Only a name can be followed by an argument list; f(1)(2) and (x)(1) are
// syntax errors, as in MATLAB.
ExprPtr Parser::parseCallOrPrimary() {
    if (check(TokenType::Identifier) && peekAhead(1).type == TokenType::LParen) {
        const Token& name = advance();
        advance();  // '('
        std::vector<ExprPtr> args = parseArgs();
        return std::make_unique<CallOrIndexExpr>(name.text, std::move(args), name.line,
                                                 name.column);
    }
    return parsePrimary();
}

// primary := NUMBER | IDENT | '(' expression ')' | matrix
ExprPtr Parser::parsePrimary() {
    const Token& token = current();
    switch (token.type) {
        case TokenType::Number:
            advance();
            return std::make_unique<NumberExpr>(token.number, token.line, token.column);
        case TokenType::Identifier:
            advance();
            return std::make_unique<IdentExpr>(token.text, token.line, token.column);
        case TokenType::LParen: {
            advance();
            ExprPtr inner = parseExpression();
            expect(TokenType::RParen);
            return inner;
        }
        case TokenType::LBracket:
            return parseMatrix();
        default:
            unexpected(token);
    }
}

// matrix := '[' [ row { (';' | NEWLINE) row } ] ']'
// Leading, repeated and trailing row separators are allowed, as in MATLAB:
// [1 2;] and [\n 1 2 \n] are both 1x2.
ExprPtr Parser::parseMatrix() {
    const Token& open = expect(TokenType::LBracket);
    std::vector<MatrixExpr::Row> rows;
    auto skipRowSeparators = [this] {
        while (check(TokenType::Semicolon) || check(TokenType::Newline)) advance();
    };

    skipRowSeparators();
    while (!check(TokenType::RBracket)) {
        rows.push_back(parseRow());
        if (check(TokenType::Semicolon) || check(TokenType::Newline)) {
            skipRowSeparators();
        } else if (!check(TokenType::RBracket)) {
            unexpected(current());
        }
    }
    advance();  // ']'
    return std::make_unique<MatrixExpr>(std::move(rows), open.line, open.column);
}

// row := expression { ',' expression }, allowing one trailing comma.
MatrixExpr::Row Parser::parseRow() {
    MatrixExpr::Row row;
    row.push_back(parseExpression());
    while (match(TokenType::Comma)) {
        if (check(TokenType::RBracket) || check(TokenType::Semicolon) ||
            check(TokenType::Newline)) {
            break;
        }
        row.push_back(parseExpression());
    }
    return row;
}

// args := [ arg { ',' arg } ] ')'   with   arg := ':' | expression
// Called after the '(' has been consumed; consumes the closing ')'.
std::vector<ExprPtr> Parser::parseArgs() {
    std::vector<ExprPtr> args;
    if (match(TokenType::RParen)) return args;
    while (true) {
        const Token& token = current();
        const TokenType next = peekAhead(1).type;
        if (token.type == TokenType::Colon &&
            (next == TokenType::Comma || next == TokenType::RParen)) {
            advance();
            args.push_back(std::make_unique<ColonExpr>(token.line, token.column));
        } else {
            args.push_back(parseExpression());
        }
        if (match(TokenType::RParen)) return args;
        expect(TokenType::Comma);
    }
}

// ---- Token helpers -----------------------------------------------------------

const Token& Parser::current() const { return tokens_[pos_]; }

const Token& Parser::peekAhead(std::size_t offset) const {
    const std::size_t i = pos_ + offset;
    return i < tokens_.size() ? tokens_[i] : tokens_.back();
}

bool Parser::check(TokenType type) const { return current().type == type; }

bool Parser::match(TokenType type) {
    if (!check(type)) return false;
    advance();
    return true;
}

const Token& Parser::advance() {
    const Token& token = tokens_[pos_];
    if (token.type != TokenType::EndOfInput) ++pos_;
    return token;
}

const Token& Parser::expect(TokenType type) {
    if (!check(type)) unexpected(current());
    return advance();
}

void Parser::unexpected(const Token& token) const {
    std::string what;
    switch (token.type) {
        case TokenType::EndOfInput: what = "Unexpected end of input"; break;
        case TokenType::Newline: what = "Unexpected end of line"; break;
        default: what = "Unexpected '" + token.text + "'"; break;
    }
    throw SyntaxError(what + " at line " + std::to_string(token.line) + ", column " +
                          std::to_string(token.column) + ".",
                      token.line, token.column);
}

Program parse(const std::string& source) {
    return Parser(tokenize(source)).parseProgram();
}

}  // namespace minilab
