// parser.hpp - recursive-descent (LL) parser for B-Minor.
//
// One parse function per non-terminal of the EBNF grammar in
// docs/02-grammar.md. Repetition in the grammar ({ ... }) becomes a loop,
// options ([ ... ]) become an if, and each choice is decided by looking at
// the current token (one token of lookahead). The single exception is a
// statement that starts with an identifier: "x : ..." is a declaration and
// "x ..." an expression, so there the parser looks at two tokens (LL(2)).
//
// Error handling (docs/04-error-handling.md):
//  * panic mode: on an unexpected token the parser reports an error, throws
//    SyntaxError to the nearest recovery point (a statement inside a block, or
//    a top-level declaration) and skips tokens until a synchronization point:
//    ';' (consumed), '}', '{', a statement keyword (if/for/while/print/return)
//    or the start of a declaration "name :".
//  * phrase-level repair for the most common slips: a missing ';' at the end
//    of a line, and a missing ')' or ']' right before '{' or ';', are reported
//    and then treated as if they had been written; parsing continues normally.
//  * cascade suppression (similar to yacc/bison): after a panic-mode error,
//    further errors are not reported until three tokens have been consumed
//    successfully or the parser has re-synchronized at a reliable point.
//    Errors repaired at phrase level do not start this quiet window, and the
//    same location is never reported twice.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "lexer/token.hpp"

namespace bminor {

class Parser {
public:
    /// `tokens` is the complete lexer output. Comments are skipped, and so are
    /// INVALID tokens: the lexer has already reported them.
    Parser(const std::vector<Token>& tokens, DiagnosticEngine& diags);

    /// Parses a whole program. Always returns a Program (possibly partial).
    std::unique_ptr<ast::Program> parseProgram();

    static constexpr std::size_t kQuietTokens = 3;    ///< tokens to consume before reporting again
    static constexpr int kMaxNestingDepth = 400;      ///< protects the C++ stack

private:
    struct SyntaxError {};  ///< thrown after an error was reported; caught at a recovery point
    friend struct NestingGuard;

    // --- token stream -----------------------------------------------------
    const Token& current() const { return toks_[pos_]; }
    const Token& lookahead(std::size_t n) const;  ///< n tokens after current()
    const Token& previous() const;
    bool check(TokenKind k) const { return current().kind == k; }
    bool atEnd() const { return check(TokenKind::EndOfFile); }
    const Token& advance();  ///< consume a token that was matched by the grammar
    void skip();             ///< discard a token during error recovery
    bool match(TokenKind k);

    // --- error reporting --------------------------------------------------
    /// Reports a syntax error unless it is probably a cascade of the previous
    /// one. `panic` = the parser is about to throw and skip tokens; only such
    /// errors open the quiet window. Returns false if the error was suppressed.
    bool report(SourceLoc loc, uint32_t length, std::string msg, bool panic);
    bool reportAt(const Token& tok, std::string msg, bool panic);
    bool reportAfterPrevious(std::string msg, bool panic);  ///< caret right after the previous token
    [[noreturn]] void fail(const Token& tok, std::string msg);
    const Token& expect(TokenKind k, const std::string& context);
    void expectOrInsert(TokenKind k, const std::string& context);
    void expectSemicolon(const std::string& context);

    // --- recovery ---------------------------------------------------------
    void synchronizeTopLevel();
    void synchronizeStatement(int braceDepthAtStart);
    void synchronizeParameterList();
    /// Called when synchronization stopped at a reliable point (after ';' or
    /// at a keyword / declaration start): errors may be reported again.
    void resynchronized() { tokensSinceError_ = kQuietTokens; }

    // --- grammar: declarations --------------------------------------------
    std::unique_ptr<ast::Decl> parseDecl(bool global);
    std::unique_ptr<ast::FuncDecl> parseFunctionRest(const Token& name, bool global);
    std::unique_ptr<ast::VarDecl> parseVariableRest(const Token& name, bool global);
    std::unique_ptr<ast::Param> parseParam();
    std::unique_ptr<ast::TypeSpec> parseType(const std::string& context);
    ast::ExprPtr parseInitializer();

    // --- grammar: statements ----------------------------------------------
    std::unique_ptr<ast::Block> parseBlock();
    ast::StmtPtr parseStatement();
    ast::StmtPtr parseIf();
    ast::StmtPtr parseFor();
    ast::StmtPtr parseWhile();
    ast::StmtPtr parsePrint();
    ast::StmtPtr parseReturn();

    // --- grammar: expressions (lowest to highest precedence) ----------------
    ast::ExprPtr parseExpr();
    ast::ExprPtr parseAssignment();
    ast::ExprPtr parseLogicalOr();
    ast::ExprPtr parseLogicalAnd();
    ast::ExprPtr parseComparison();
    ast::ExprPtr parseAdditive();
    ast::ExprPtr parseMultiplicative();
    ast::ExprPtr parseExponent();
    ast::ExprPtr parseUnary();
    ast::ExprPtr parsePostfix();
    ast::ExprPtr parsePrimary();

    /// True when the token right before toks_[i] was flagged by the lexer
    /// (an INVALID character that was dropped, or a malformed literal).
    /// A syntax error at such a token is a side effect of the lexical error
    /// that was already reported, so it is not reported again.
    bool afterLexicalError() const { return afterBadToken_[pos_] != 0; }

    std::vector<Token> toks_;
    std::vector<uint8_t> afterBadToken_;
    std::size_t pos_ = 0;
    DiagnosticEngine& diags_;
    std::size_t tokensSinceError_ = kQuietTokens;
    uint32_t lastErrorOffset_ = UINT32_MAX;  ///< offset of the last reported error
    int braceDepth_ = 0;  ///< '{' consumed and not yet closed
    int nesting_ = 0;     ///< current recursion depth of the parse functions
};

/// Convenience wrapper: parse a token stream into a Program.
std::unique_ptr<ast::Program> parse(const std::vector<Token>& tokens, DiagnosticEngine& diags);

}  // namespace bminor
