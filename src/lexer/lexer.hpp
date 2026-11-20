// lexer.hpp - the B-Minor lexical analyzer.
//
// The lexer is a directly-coded DFA: next() is the start state, it looks at
// one character and jumps to a sub-automaton (identifier, number, string,
// char, comment, operator). Each sub-automaton keeps consuming while a
// transition exists and stops in its last accepting state, which gives the
// longest-match (maximal munch) rule. See docs/01-lexical-spec.md for the
// regular expressions and the state diagram.
//
// The lexer never throws and never stops early: bad input becomes an INVALID
// token (or a literal flagged `malformed`), an error is reported, and
// scanning resumes right after the bad text.
#pragma once

#include <iosfwd>
#include <vector>

#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "lexer/token.hpp"

namespace bminor {

class Lexer {
public:
    /// Maximum identifier / string length (Thain, Appendix B.2: "up to 256 characters").
    static constexpr std::size_t kMaxNameLength = 256;

    Lexer(const SourceFile& source, DiagnosticEngine& diags);

    /// Returns the next token, comments included. After the end of input
    /// it keeps returning EndOfFile.
    Token next();

    /// Lexes the whole file. The result always ends with one EndOfFile token.
    std::vector<Token> tokenize();

private:
    // --- cursor ---------------------------------------------------------
    bool atEnd() const { return pos_ >= text_.size(); }
    unsigned char peek(std::size_t ahead = 0) const {
        return pos_ + ahead < text_.size() ? static_cast<unsigned char>(text_[pos_ + ahead]) : '\0';
    }
    unsigned char advance();
    SourceLoc here() const;

    // --- sub-automata ---------------------------------------------------
    void skipWhitespace();
    Token lexIdentifierOrKeyword(std::size_t start, SourceLoc loc);
    Token lexNumber(std::size_t start, SourceLoc loc);
    Token lexCharLiteral(std::size_t start, SourceLoc loc);
    Token lexStringLiteral(std::size_t start, SourceLoc loc);
    Token lexLineComment(std::size_t start, SourceLoc loc);
    Token lexBlockComment(std::size_t start, SourceLoc loc);
    Token lexInvalid(std::size_t start, SourceLoc loc, const char* hint = nullptr);

    /// Called with the cursor just after a backslash; consumes the escaped
    /// character and returns its value. Precondition: !atEnd() && peek() != '\n'.
    char readEscape(SourceLoc backslashLoc);

    Token make(TokenKind kind, std::size_t start, SourceLoc loc) const;
    void error(SourceLoc loc, uint32_t length, std::string message);

    const SourceFile& source_;
    const std::string& text_;
    DiagnosticEngine& diags_;
    std::size_t pos_ = 0;
    uint32_t line_ = 1;
    uint32_t column_ = 1;
};

/// Convenience: lex a file and drop comment tokens (what the parser consumes).
std::vector<Token> withoutTrivia(const std::vector<Token>& tokens);

}  // namespace bminor

namespace bminor {
/// Writes the token stream as an aligned table (used by `bminor --tokens`):
///   LINE:COL  CATEGORY    KIND          LEXEME          [value / error flag]
void dumpTokens(std::ostream& os, const std::vector<Token>& tokens);
}  // namespace bminor
