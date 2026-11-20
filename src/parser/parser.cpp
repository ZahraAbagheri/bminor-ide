#include "parser/parser.hpp"

#include <utility>

namespace bminor {

using namespace ast;

// Limits recursion depth so absurdly nested input ("((((((...") produces a
// syntax error instead of a stack overflow.
struct NestingGuard {
    Parser& p;
    explicit NestingGuard(Parser& parser) : p(parser) {
        if (++p.nesting_ > Parser::kMaxNestingDepth) {
            --p.nesting_;
            p.fail(p.current(), "program is nested too deeply (more than " +
                                    std::to_string(Parser::kMaxNestingDepth) + " levels)");
        }
    }
    ~NestingGuard() { --p.nesting_; }
    NestingGuard(const NestingGuard&) = delete;
    NestingGuard& operator=(const NestingGuard&) = delete;
};

namespace {

bool startsExpression(TokenKind k) {
    switch (k) {
        case TokenKind::Identifier:
        case TokenKind::IntegerLiteral:
        case TokenKind::CharLiteral:
        case TokenKind::StringLiteral:
        case TokenKind::KwTrue:
        case TokenKind::KwFalse:
        case TokenKind::LParen:
        case TokenKind::Minus:
        case TokenKind::Bang: return true;
        default: return false;
    }
}

bool startsStatement(TokenKind k) {
    switch (k) {
        case TokenKind::KwIf:
        case TokenKind::KwFor:
        case TokenKind::KwWhile:
        case TokenKind::KwPrint:
        case TokenKind::KwReturn:
        case TokenKind::LBrace: return true;
        default: return startsExpression(k);
    }
}

std::string quoted(TokenKind k) { return std::string("'") + tokenSpelling(k) + "'"; }

}  // namespace

// ===========================================================================
// Token stream
// ===========================================================================

Parser::Parser(const std::vector<Token>& tokens, DiagnosticEngine& diags) : diags_(diags) {
    toks_.reserve(tokens.size() + 1);
    bool bad = false;  // was the previous significant token flagged by the lexer?
    for (const Token& t : tokens) {
        if (t.isTrivia()) continue;
        if (t.is(TokenKind::Invalid)) {
            bad = true;
            continue;
        }
        toks_.push_back(t);
        afterBadToken_.push_back(bad ? 1 : 0);
        bad = t.malformed;
        if (t.is(TokenKind::EndOfFile)) break;
    }
    if (toks_.empty() || !toks_.back().is(TokenKind::EndOfFile)) {
        Token eof;
        eof.kind = TokenKind::EndOfFile;
        if (!tokens.empty()) eof.loc = tokens.back().loc;
        toks_.push_back(eof);
        afterBadToken_.push_back(bad ? 1 : 0);
    }
}

const Token& Parser::lookahead(std::size_t n) const {
    std::size_t i = pos_ + n;
    return i < toks_.size() ? toks_[i] : toks_.back();
}

const Token& Parser::previous() const { return toks_[pos_ > 0 ? pos_ - 1 : 0]; }

void Parser::skip() {
    if (atEnd()) return;
    if (check(TokenKind::LBrace)) ++braceDepth_;
    if (check(TokenKind::RBrace) && braceDepth_ > 0) --braceDepth_;
    ++pos_;
}

const Token& Parser::advance() {
    const Token& t = current();
    skip();
    ++tokensSinceError_;
    return t;
}

bool Parser::match(TokenKind k) {
    if (!check(k)) return false;
    advance();
    return true;
}

// ===========================================================================
// Error reporting
// ===========================================================================

bool Parser::report(SourceLoc loc, uint32_t length, std::string msg, bool panic) {
    bool quiet = tokensSinceError_ < kQuietTokens;
    if (panic) tokensSinceError_ = 0;
    if (quiet || loc.offset == lastErrorOffset_) return false;  // cascade or duplicate
    lastErrorOffset_ = loc.offset;
    diags_.error(Phase::Syntax, loc, length, std::move(msg));
    return true;
}

bool Parser::reportAt(const Token& tok, std::string msg, bool panic) {
    return report(tok.loc, tok.length(), std::move(msg), panic);
}

bool Parser::reportAfterPrevious(std::string msg, bool panic) {
    if (pos_ == 0 || !previous().loc.file) return reportAt(current(), std::move(msg), panic);
    const Token& prev = previous();
    SourceLoc loc = prev.loc.file->locForOffset(prev.endOffset());
    return report(loc, 1, std::move(msg), panic);
}

void Parser::fail(const Token& tok, std::string msg) {
    if (&tok == &current() && afterLexicalError()) {
        tokensSinceError_ = 0;  // already explained by the lexer; just recover
    } else {
        reportAt(tok, std::move(msg), /*panic=*/true);
    }
    throw SyntaxError{};
}

const Token& Parser::expect(TokenKind k, const std::string& context) {
    if (check(k)) return advance();
    if (afterLexicalError()) {
        tokensSinceError_ = 0;
        throw SyntaxError{};
    }
    std::string what = (k == TokenKind::Identifier) ? std::string("a name") : quoted(k);
    std::string msg = "expected " + what + " " + context + ", found " + describeToken(current());
    // For a missing delimiter the error is right after the previous token
    // (where the delimiter should have been); otherwise point at the bad token.
    if (categoryOf(k) == TokenCategory::Delimiter) {
        reportAfterPrevious(std::move(msg), /*panic=*/true);
    } else {
        reportAt(current(), std::move(msg), /*panic=*/true);
    }
    throw SyntaxError{};
}

// Phrase-level repair for a missing ')' or ']': if the next token is one that
// could only follow the closer ('{' or ';' or '}' or end of file), report the
// error and pretend the closer was there.
void Parser::expectOrInsert(TokenKind k, const std::string& context) {
    if (match(k)) return;
    bool insertable = check(TokenKind::LBrace) || check(TokenKind::Semicolon) || check(TokenKind::RBrace) || atEnd();
    if (afterLexicalError()) {
        if (insertable) return;
        tokensSinceError_ = 0;
        throw SyntaxError{};
    }
    reportAfterPrevious("expected " + quoted(k) + " " + context + ", found " + describeToken(current()),
                        /*panic=*/!insertable);
    if (!insertable) throw SyntaxError{};
}

// Phrase-level repair for a missing ';': when the next token is on a later
// line (or is '}' / end of file), the ';' was most likely just forgotten.
void Parser::expectSemicolon(const std::string& context) {
    if (match(TokenKind::Semicolon)) return;
    bool insertable = atEnd() || check(TokenKind::RBrace) || current().loc.line > previous().loc.line;
    if (afterLexicalError()) {  // e.g. the ';' was swallowed by an unterminated string
        if (insertable) return;
        tokensSinceError_ = 0;
        throw SyntaxError{};
    }
    std::string msg;
    if (previous().is(TokenKind::Identifier) && isTypeKeyword(current().kind)) {
        msg = "expected ':' between the name and the type of a declaration (B-Minor syntax is 'x: integer')";
    } else {
        msg = "expected ';' " + context + ", found " + describeToken(current());
    }
    reportAfterPrevious(std::move(msg), /*panic=*/!insertable);
    if (!insertable) throw SyntaxError{};
}

// ===========================================================================
// Panic-mode synchronization
// ===========================================================================

// Inside a block: skip to the end of the broken statement. Braces opened by
// the broken statement itself (e.g. an initializer list) are skipped as a
// unit, so their '}' is not mistaken for the end of the enclosing block.
void Parser::synchronizeStatement(int braceDepthAtStart) {
    while (!atEnd()) {
        if (braceDepth_ <= braceDepthAtStart) {
            switch (current().kind) {
                case TokenKind::Semicolon:  // end of the bad statement
                    skip();
                    resynchronized();
                    return;
                case TokenKind::RBrace:  // end of the enclosing block
                case TokenKind::LBrace:  // a block: parse it as a statement
                    return;
                case TokenKind::KwIf:
                case TokenKind::KwFor:
                case TokenKind::KwWhile:
                case TokenKind::KwPrint:
                case TokenKind::KwReturn:
                    resynchronized();
                    return;
                case TokenKind::Identifier:
                    if (lookahead(1).is(TokenKind::Colon)) {  // start of a declaration
                        resynchronized();
                        return;
                    }
                    break;
                default: break;
            }
        }
        skip();
    }
}

// At global scope: skip to the start of the next declaration. A function body
// that cannot be parsed is skipped as a whole ('{' ... matching '}').
void Parser::synchronizeTopLevel() {
    while (!atEnd()) {
        if (braceDepth_ == 0) {
            if (check(TokenKind::Semicolon)) {
                skip();
                resynchronized();
                return;
            }
            if (check(TokenKind::Identifier) && lookahead(1).is(TokenKind::Colon)) {
                resynchronized();
                return;
            }
            if (check(TokenKind::RBrace)) {  // stray '}'
                skip();
                return;
            }
        } else if (braceDepth_ == 1 && check(TokenKind::RBrace)) {
            skip();  // closes the body we were skipping
            resynchronized();
            return;
        }
        skip();
    }
}

// Inside a parameter list: skip to its closing ')' (consumed), or stop before
// '=', '{' or ';' if the ')' is missing. The function itself is kept.
void Parser::synchronizeParameterList() {
    int parens = 0;
    while (!atEnd()) {
        if (check(TokenKind::LParen)) {
            ++parens;
        } else if (check(TokenKind::RParen)) {
            if (parens == 0) {
                skip();
                resynchronized();
                return;
            }
            --parens;
        } else if (parens == 0 &&
                   (check(TokenKind::Equal) || check(TokenKind::LBrace) || check(TokenKind::Semicolon))) {
            resynchronized();
            return;
        }
        skip();
    }
}

// ===========================================================================
// program = { decl } EOF ;
// ===========================================================================

std::unique_ptr<Program> Parser::parseProgram() {
    auto program = std::make_unique<Program>(current().loc);
    while (!atEnd()) {
        std::size_t before = pos_;
        try {
            program->decls.push_back(parseDecl(/*global=*/true));
        } catch (const SyntaxError&) {
            synchronizeTopLevel();
            if (pos_ == before) skip();  // always make progress
        }
    }
    return program;
}

// ===========================================================================
// Declarations
//   decl      = IDENT ":" ( func_rest | var_rest ) ;
//   var_rest  = type [ "=" initializer ] ";" ;
//   func_rest = "function" type "(" [ param { "," param } ] ")" ( ";" | "=" block ) ;
// ===========================================================================

std::unique_ptr<Decl> Parser::parseDecl(bool global) {
    if (!check(TokenKind::Identifier)) {
        const Token& t = current();
        if (global && startsStatement(t.kind)) {
            fail(t, "statements are only allowed inside a function body; expected a declaration, found " +
                        describeToken(t));
        }
        if (global && isTypeKeyword(t.kind)) {
            fail(t, "B-Minor declarations start with the name: write 'name: " + t.lexeme + " ...'");
        }
        fail(t, "expected a declaration ('name: type ...'), found " + describeToken(t));
    }
    const Token& name = advance();
    expect(TokenKind::Colon, "after '" + name.lexeme + "' in its declaration");
    if (check(TokenKind::KwFunction)) return parseFunctionRest(name, global);
    return parseVariableRest(name, global);
}

std::unique_ptr<FuncDecl> Parser::parseFunctionRest(const Token& name, bool global) {
    advance();  // 'function'
    auto fn = std::make_unique<FuncDecl>(name.loc, name.lexeme);
    fn->isGlobal = global;
    fn->returnType = parseType("as the return type of '" + name.lexeme + "'");
    expect(TokenKind::LParen, "to start the parameter list of '" + name.lexeme + "'");
    try {
        if (!check(TokenKind::RParen)) {
            do {
                fn->params.push_back(parseParam());
            } while (match(TokenKind::Comma));
        }
        expectOrInsert(TokenKind::RParen, "to close the parameter list");
    } catch (const SyntaxError&) {
        synchronizeParameterList();  // keep the function, drop the broken parameter
    }

    if (match(TokenKind::Semicolon)) return fn;  // prototype
    if (check(TokenKind::Equal) || check(TokenKind::LBrace)) {
        if (!match(TokenKind::Equal)) {
            reportAfterPrevious("expected '=' between the function header and its body", /*panic=*/false);
        }
        if (!global) {
            report(name.loc, name.length(),
                   "function '" + name.lexeme + "' is defined inside another function; B-Minor does not allow "
                   "nested function definitions",
                   /*panic=*/false);
        }
        fn->body = parseBlock();
        return fn;
    }
    fail(current(), "expected ';' (prototype) or '= {' (function body) after the header of '" + name.lexeme +
                        "', found " + describeToken(current()));
}

std::unique_ptr<Param> Parser::parseParam() {
    const Token& n = expect(TokenKind::Identifier, "for a parameter");
    auto p = std::make_unique<Param>(n.loc, n.lexeme);
    expect(TokenKind::Colon, "after parameter '" + n.lexeme + "'");
    p->declType = parseType("for parameter '" + n.lexeme + "'");
    return p;
}

std::unique_ptr<VarDecl> Parser::parseVariableRest(const Token& name, bool global) {
    auto v = std::make_unique<VarDecl>(name.loc, name.lexeme);
    v->isGlobal = global;
    v->declType = parseType("for '" + name.lexeme + "'");
    if (match(TokenKind::Equal)) v->init = parseInitializer();
    expectSemicolon("after the declaration of '" + name.lexeme + "'");
    return v;
}

// type = "integer" | "boolean" | "char" | "string" | "void"
//      | "array" "[" [ expr ] "]" type ;
std::unique_ptr<TypeSpec> Parser::parseType(const std::string& context) {
    NestingGuard guard(*this);
    const Token& t = current();
    auto simple = [&](TypeKind k) {
        advance();
        return std::make_unique<TypeSpec>(t.loc, k);
    };
    switch (t.kind) {
        case TokenKind::KwInteger: return simple(TypeKind::Integer);
        case TokenKind::KwBoolean: return simple(TypeKind::Boolean);
        case TokenKind::KwChar: return simple(TypeKind::Char);
        case TokenKind::KwString: return simple(TypeKind::String);
        case TokenKind::KwVoid: return simple(TypeKind::Void);
        case TokenKind::KwArray: {
            advance();
            auto ty = std::make_unique<TypeSpec>(t.loc, TypeKind::Array);
            expect(TokenKind::LBracket, "after 'array'");
            if (!check(TokenKind::RBracket)) ty->arraySize = parseExpr();
            expectOrInsert(TokenKind::RBracket, "after the array size");
            ty->element = parseType("as the array element type");
            return ty;
        }
        case TokenKind::KwFunction:
            fail(t, "a function type is only allowed directly in a declaration ('name: function type (...)')");
        case TokenKind::Identifier:
            fail(t, "unknown type '" + t.lexeme + "'; expected integer, boolean, char, string, void or array");
        default: fail(t, "expected a type " + context + ", found " + describeToken(t));
    }
}

// initializer = expr | "{" [ initializer { "," initializer } ] "}" ;
ExprPtr Parser::parseInitializer() {
    NestingGuard guard(*this);
    if (!check(TokenKind::LBrace)) return parseExpr();
    auto list = std::make_unique<InitList>(advance().loc);
    if (!check(TokenKind::RBrace)) {
        do {
            list->elements.push_back(parseInitializer());
        } while (match(TokenKind::Comma));
    }
    expect(TokenKind::RBrace, "to close the initializer list");
    return list;
}

// ===========================================================================
// Statements
//   block = "{" { stmt } "}" ;
//   stmt  = decl | if_stmt | for_stmt | print_stmt | return_stmt | block | expr ";" ;
// ===========================================================================

std::unique_ptr<Block> Parser::parseBlock() {
    const Token& open = expect(TokenKind::LBrace, "to start a block");
    auto block = std::make_unique<Block>(open.loc);
    const int depth = braceDepth_;  // depth inside this block
    while (!check(TokenKind::RBrace) && !atEnd()) {
        std::size_t before = pos_;
        try {
            block->stmts.push_back(parseStatement());
        } catch (const SyntaxError&) {
            synchronizeStatement(depth);
            if (pos_ == before && !check(TokenKind::RBrace)) skip();
        }
    }
    if (check(TokenKind::RBrace)) {
        block->endLoc = current().loc;
        advance();
    } else if (reportAt(current(), "expected '}' to close the block, found end of file", /*panic=*/false)) {
        diags_.addNote(open.loc, "the block was opened here");
    }
    return block;
}

StmtPtr Parser::parseStatement() {
    NestingGuard guard(*this);
    const Token& t = current();
    switch (t.kind) {
        case TokenKind::Identifier:
            if (lookahead(1).is(TokenKind::Colon)) {  // LL(2): "x :" starts a declaration
                SourceLoc loc = t.loc;
                return std::make_unique<DeclStmt>(loc, parseDecl(/*global=*/false));
            }
            break;
        case TokenKind::KwIf: return parseIf();
        case TokenKind::KwFor: return parseFor();
        case TokenKind::KwWhile: return parseWhile();
        case TokenKind::KwPrint: return parsePrint();
        case TokenKind::KwReturn: return parseReturn();
        case TokenKind::LBrace: return parseBlock();
        case TokenKind::KwElse:
            // Report, drop the 'else', and parse what follows as a normal statement.
            reportAt(t, "'else' without a matching 'if'", /*panic=*/false);
            skip();
            return parseStatement();
        default: break;
    }
    if (isTypeKeyword(t.kind)) {
        fail(t, "B-Minor declarations start with the name: write 'name: " + t.lexeme + " ...'");
    }
    if (!startsExpression(t.kind)) {
        std::string msg = "expected a statement, found " + describeToken(t);
        if (t.is(TokenKind::PlusPlus) || t.is(TokenKind::MinusMinus)) {
            msg += " (B-Minor only has postfix " + t.lexeme + ", e.g. 'x" + t.lexeme + "')";
        }
        fail(t, msg);
    }
    SourceLoc loc = t.loc;
    ExprPtr e = parseExpr();
    expectSemicolon("after the expression");
    return std::make_unique<ExprStmt>(loc, std::move(e));
}

// if_stmt = "if" "(" expr ")" stmt [ "else" stmt ] ;
// The dangling else binds to the nearest if: parseIf greedily takes an 'else'.
StmtPtr Parser::parseIf() {
    auto s = std::make_unique<IfStmt>(advance().loc);
    expect(TokenKind::LParen, "after 'if'");
    s->cond = parseExpr();
    expectOrInsert(TokenKind::RParen, "after the if condition");
    s->thenStmt = parseStatement();
    if (match(TokenKind::KwElse)) s->elseStmt = parseStatement();
    return s;
}

// for_stmt = "for" "(" [ expr ] ";" [ expr ] ";" [ expr ] ")" stmt ;
StmtPtr Parser::parseFor() {
    auto s = std::make_unique<ForStmt>(advance().loc);
    expect(TokenKind::LParen, "after 'for'");
    if (!check(TokenKind::Semicolon)) s->init = parseExpr();
    expect(TokenKind::Semicolon, "after the for-loop initializer");
    if (!check(TokenKind::Semicolon)) s->cond = parseExpr();
    expect(TokenKind::Semicolon, "after the for-loop condition");
    if (!check(TokenKind::RParen)) s->step = parseExpr();
    expectOrInsert(TokenKind::RParen, "to close the for-loop header");
    s->body = parseStatement();
    return s;
}

// 'while' is a reserved word in B-Minor but not a statement. We report it and
// parse "while (cond) stmt" as the equivalent "for (; cond ;) stmt" so the
// rest of the function still gets a proper AST.
StmtPtr Parser::parseWhile() {
    const Token& kw = advance();
    reportAt(kw, "B-Minor has no while loop ('while' is only reserved); write 'for( ; condition ; )' instead",
             /*panic=*/false);
    auto s = std::make_unique<ForStmt>(kw.loc);
    expect(TokenKind::LParen, "after 'while'");
    s->cond = parseExpr();
    expectOrInsert(TokenKind::RParen, "after the loop condition");
    s->body = parseStatement();
    return s;
}

// print_stmt = "print" [ expr { "," expr } ] ";" ;
StmtPtr Parser::parsePrint() {
    auto s = std::make_unique<PrintStmt>(advance().loc);
    if (!check(TokenKind::Semicolon) && !check(TokenKind::RBrace)) {
        do {
            s->args.push_back(parseExpr());
        } while (match(TokenKind::Comma));
    }
    expectSemicolon("after the print statement");
    return s;
}

// return_stmt = "return" [ expr ] ";" ;
StmtPtr Parser::parseReturn() {
    auto s = std::make_unique<ReturnStmt>(advance().loc);
    if (!check(TokenKind::Semicolon) && !check(TokenKind::RBrace)) s->value = parseExpr();
    expectSemicolon("after the return statement");
    return s;
}

// ===========================================================================
// Expressions. One function per precedence level, lowest first:
//   expr        = assignment ;
//   assignment  = logic_or [ "=" assignment ] ;               right assoc.
//   logic_or    = logic_and { "||" logic_and } ;
//   logic_and   = comparison { "&&" comparison } ;
//   comparison  = additive { ("<"|"<="|">"|">="|"=="|"!=") additive } ;
//   additive    = multiplicative { ("+"|"-") multiplicative } ;
//   multiplicative = exponent { ("*"|"/"|"%") exponent } ;
//   exponent    = unary [ "^" exponent ] ;                    right assoc.
//   unary       = ("-"|"!") unary | postfix ;
//   postfix     = primary { "[" expr "]" | "(" [ args ] ")" | "++" | "--" } ;
//   primary     = IDENT | INT_LIT | CHAR_LIT | STRING_LIT | "true" | "false"
//               | "(" expr ")" ;
// The { ... } loops build left-associative trees: this is the left-recursion
// free form of rules such as  additive = additive "+" multiplicative | ...
// ===========================================================================

ExprPtr Parser::parseExpr() { return parseAssignment(); }

ExprPtr Parser::parseAssignment() {
    NestingGuard guard(*this);
    ExprPtr lhs = parseLogicalOr();
    if (!check(TokenKind::Equal)) return lhs;
    const Token& eq = advance();
    ExprPtr rhs = parseAssignment();
    // The grammar lets any logic_or appear on the left (a "covering grammar"),
    // because LL(1) cannot know in advance that an '=' is coming. Here we
    // check that the left side really is an l-value.
    if (lhs->kind != NodeKind::Identifier && lhs->kind != NodeKind::IndexExpr) {
        report(lhs->loc, 1, "the left side of '=' must be a variable or an array element", /*panic=*/false);
    }
    SourceLoc loc = lhs->loc;
    return std::make_unique<AssignExpr>(loc, std::move(lhs), eq.loc, std::move(rhs));
}

namespace {
ExprPtr makeBinary(ExprPtr lhs, BinaryOp op, const Token& opTok, ExprPtr rhs) {
    SourceLoc loc = lhs->loc;
    return std::make_unique<BinaryExpr>(loc, op, opTok.loc, std::move(lhs), std::move(rhs));
}
}  // namespace

ExprPtr Parser::parseLogicalOr() {
    ExprPtr e = parseLogicalAnd();
    while (check(TokenKind::PipePipe)) {
        const Token& op = advance();
        e = makeBinary(std::move(e), BinaryOp::Or, op, parseLogicalAnd());
    }
    return e;
}

ExprPtr Parser::parseLogicalAnd() {
    ExprPtr e = parseComparison();
    while (check(TokenKind::AmpAmp)) {
        const Token& op = advance();
        e = makeBinary(std::move(e), BinaryOp::And, op, parseComparison());
    }
    return e;
}

ExprPtr Parser::parseComparison() {
    ExprPtr e = parseAdditive();
    for (;;) {
        BinaryOp op;
        switch (current().kind) {
            case TokenKind::Less: op = BinaryOp::Lt; break;
            case TokenKind::LessEqual: op = BinaryOp::Le; break;
            case TokenKind::Greater: op = BinaryOp::Gt; break;
            case TokenKind::GreaterEqual: op = BinaryOp::Ge; break;
            case TokenKind::EqualEqual: op = BinaryOp::Eq; break;
            case TokenKind::BangEqual: op = BinaryOp::Ne; break;
            default: return e;
        }
        const Token& opTok = advance();
        e = makeBinary(std::move(e), op, opTok, parseAdditive());
    }
}

ExprPtr Parser::parseAdditive() {
    ExprPtr e = parseMultiplicative();
    while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
        const Token& opTok = advance();
        BinaryOp op = opTok.is(TokenKind::Plus) ? BinaryOp::Add : BinaryOp::Sub;
        e = makeBinary(std::move(e), op, opTok, parseMultiplicative());
    }
    return e;
}

ExprPtr Parser::parseMultiplicative() {
    ExprPtr e = parseExponent();
    for (;;) {
        BinaryOp op;
        switch (current().kind) {
            case TokenKind::Star: op = BinaryOp::Mul; break;
            case TokenKind::Slash: op = BinaryOp::Div; break;
            case TokenKind::Percent: op = BinaryOp::Mod; break;
            default: return e;
        }
        const Token& opTok = advance();
        e = makeBinary(std::move(e), op, opTok, parseExponent());
    }
}

// Right associative: 2^3^2 == 2^(3^2). Recursion on the right side gives that.
ExprPtr Parser::parseExponent() {
    NestingGuard guard(*this);
    ExprPtr base = parseUnary();
    if (!check(TokenKind::Caret)) return base;
    const Token& opTok = advance();
    return makeBinary(std::move(base), BinaryOp::Pow, opTok, parseExponent());
}

ExprPtr Parser::parseUnary() {
    NestingGuard guard(*this);
    if (check(TokenKind::Minus) || check(TokenKind::Bang)) {
        const Token& opTok = advance();
        UnaryOp op = opTok.is(TokenKind::Minus) ? UnaryOp::Neg : UnaryOp::Not;
        ExprPtr operand = parseUnary();
        return std::make_unique<UnaryExpr>(opTok.loc, op, std::move(operand));
    }
    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    ExprPtr e = parsePrimary();
    for (;;) {
        SourceLoc loc = e->loc;
        if (match(TokenKind::LBracket)) {
            ExprPtr index = parseExpr();
            expectOrInsert(TokenKind::RBracket, "to close the array index");
            e = std::make_unique<IndexExpr>(loc, std::move(e), std::move(index));
        } else if (match(TokenKind::LParen)) {
            auto call = std::make_unique<CallExpr>(loc, std::move(e));
            if (!check(TokenKind::RParen)) {
                do {
                    call->args.push_back(parseExpr());
                } while (match(TokenKind::Comma));
            }
            expectOrInsert(TokenKind::RParen, "to close the argument list");
            e = std::move(call);
        } else if (check(TokenKind::PlusPlus) || check(TokenKind::MinusMinus)) {
            PostfixOp op = advance().is(TokenKind::PlusPlus) ? PostfixOp::Inc : PostfixOp::Dec;
            e = std::make_unique<PostfixExpr>(loc, op, std::move(e));
        } else {
            return e;
        }
    }
}

ExprPtr Parser::parsePrimary() {
    const Token& t = current();
    switch (t.kind) {
        case TokenKind::Identifier: advance(); return std::make_unique<Identifier>(t.loc, t.lexeme);
        case TokenKind::IntegerLiteral: advance(); return std::make_unique<IntLiteral>(t.loc, t.intValue);
        case TokenKind::CharLiteral:
            advance();
            return std::make_unique<CharLiteral>(t.loc, static_cast<char>(t.intValue), t.lexeme);
        case TokenKind::StringLiteral:
            advance();
            return std::make_unique<StringLiteral>(t.loc, t.strValue, t.lexeme);
        case TokenKind::KwTrue: advance(); return std::make_unique<BoolLiteral>(t.loc, true);
        case TokenKind::KwFalse: advance(); return std::make_unique<BoolLiteral>(t.loc, false);
        case TokenKind::LParen: {
            advance();
            ExprPtr e = parseExpr();
            expectOrInsert(TokenKind::RParen, "to close the parenthesized expression");
            return e;
        }
        case TokenKind::PlusPlus:
        case TokenKind::MinusMinus:
            fail(t, "B-Minor only has postfix " + t.lexeme + " (write 'x" + t.lexeme + "', not '" + t.lexeme + "x')");
        default: fail(t, "expected an expression, found " + describeToken(t));
    }
}

std::unique_ptr<Program> parse(const std::vector<Token>& tokens, DiagnosticEngine& diags) {
    Parser p(tokens, diags);
    return p.parseProgram();
}

}  // namespace bminor
