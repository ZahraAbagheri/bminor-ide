#include "lexer/lexer.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>

namespace bminor {

namespace {

bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }
bool isLetter(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isIdentStart(unsigned char c) { return isLetter(c) || c == '_'; }
bool isIdentPart(unsigned char c) { return isIdentStart(c) || isDigit(c); }
// Thain B.2: whitespace is any combination of tabs, spaces, linefeeds and carriage returns.
bool isWhitespace(unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/// Length in bytes of the UTF-8 sequence that starts with `lead`
/// (1 for ASCII and for stray bytes, so the lexer always makes progress).
std::size_t utf8SequenceLength(unsigned char lead) {
    if (lead >= 0xF0 && lead <= 0xF4) return 4;
    if (lead >= 0xE0) return lead <= 0xEF ? 3 : 1;
    if (lead >= 0xC2 && lead <= 0xDF) return 2;
    return 1;
}

std::string describeChar(std::string_view bytes) {
    unsigned char c = static_cast<unsigned char>(bytes[0]);
    char buf[32];
    if (bytes.size() > 1) return "non-ASCII character '" + std::string(bytes) + "'";
    if (c < 0x20 || c >= 0x7f) {
        std::snprintf(buf, sizeof buf, "byte 0x%02X", c);
        return buf;
    }
    return std::string("character '") + static_cast<char>(c) + "'";
}

}  // namespace

Lexer::Lexer(const SourceFile& source, DiagnosticEngine& diags)
    : source_(source), text_(source.text()), diags_(diags) {
    // Skip a UTF-8 byte order mark written by some Windows editors.
    if (text_.size() >= 3 && static_cast<unsigned char>(text_[0]) == 0xEF &&
        static_cast<unsigned char>(text_[1]) == 0xBB && static_cast<unsigned char>(text_[2]) == 0xBF) {
        pos_ = 3;
    }
}

unsigned char Lexer::advance() {
    unsigned char c = static_cast<unsigned char>(text_[pos_++]);
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else if (!isUtf8Continuation(c)) {
        ++column_;  // columns count code points, not bytes
    }
    return c;
}

SourceLoc Lexer::here() const {
    SourceLoc loc;
    loc.file = &source_;
    loc.line = line_;
    loc.column = column_;
    loc.offset = static_cast<uint32_t>(pos_);
    return loc;
}

Token Lexer::make(TokenKind kind, std::size_t start, SourceLoc loc) const {
    Token t;
    t.kind = kind;
    t.lexeme = text_.substr(start, pos_ - start);
    t.loc = loc;
    return t;
}

void Lexer::error(SourceLoc loc, uint32_t length, std::string message) {
    diags_.error(Phase::Lexical, loc, length, std::move(message));
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> out;
    for (;;) {
        out.push_back(next());
        if (out.back().is(TokenKind::EndOfFile)) break;
    }
    return out;
}

void Lexer::skipWhitespace() {
    while (!atEnd() && isWhitespace(peek())) advance();
}

// ---------------------------------------------------------------------------
// Start state S0: choose a sub-automaton from the first character.
// ---------------------------------------------------------------------------
Token Lexer::next() {
    skipWhitespace();
    const std::size_t start = pos_;
    const SourceLoc loc = here();
    if (atEnd()) return make(TokenKind::EndOfFile, start, loc);

    const unsigned char c = peek();
    if (isIdentStart(c)) return lexIdentifierOrKeyword(start, loc);
    if (isDigit(c)) return lexNumber(start, loc);

    // Operators and delimiters. For every character that can begin a
    // two-character operator we look one character ahead and take the longer
    // token when it exists (maximal munch): "<=" is LE, never LT followed by ASSIGN.
    auto one = [&](TokenKind k) {
        advance();
        return make(k, start, loc);
    };
    auto oneOrTwo = [&](unsigned char second, TokenKind two, TokenKind single) {
        advance();
        if (peek() == second) {
            advance();
            return make(two, start, loc);
        }
        return make(single, start, loc);
    };

    switch (c) {
        case '\'': return lexCharLiteral(start, loc);
        case '"': return lexStringLiteral(start, loc);
        case '/':
            if (peek(1) == '/') return lexLineComment(start, loc);
            if (peek(1) == '*') return lexBlockComment(start, loc);
            return one(TokenKind::Slash);
        case '+': return oneOrTwo('+', TokenKind::PlusPlus, TokenKind::Plus);
        case '-': return oneOrTwo('-', TokenKind::MinusMinus, TokenKind::Minus);
        case '<': return oneOrTwo('=', TokenKind::LessEqual, TokenKind::Less);
        case '>': return oneOrTwo('=', TokenKind::GreaterEqual, TokenKind::Greater);
        case '=': return oneOrTwo('=', TokenKind::EqualEqual, TokenKind::Equal);
        case '!': return oneOrTwo('=', TokenKind::BangEqual, TokenKind::Bang);
        case '&':
            if (peek(1) == '&') {
                advance();
                advance();
                return make(TokenKind::AmpAmp, start, loc);
            }
            return lexInvalid(start, loc, "B-Minor has no bitwise '&'; did you mean '&&'?");
        case '|':
            if (peek(1) == '|') {
                advance();
                advance();
                return make(TokenKind::PipePipe, start, loc);
            }
            return lexInvalid(start, loc, "B-Minor has no bitwise '|'; did you mean '||'?");
        case '*': return one(TokenKind::Star);
        case '%': return one(TokenKind::Percent);
        case '^': return one(TokenKind::Caret);
        case '(': return one(TokenKind::LParen);
        case ')': return one(TokenKind::RParen);
        case '[': return one(TokenKind::LBracket);
        case ']': return one(TokenKind::RBracket);
        case '{': return one(TokenKind::LBrace);
        case '}': return one(TokenKind::RBrace);
        case ',': return one(TokenKind::Comma);
        case ';': return one(TokenKind::Semicolon);
        case ':': return one(TokenKind::Colon);
        default: return lexInvalid(start, loc);
    }
}

// ---------------------------------------------------------------------------
// Identifier / keyword:  [a-zA-Z_][a-zA-Z0-9_]*
// The whole word is read first (longest match), then the keyword table is
// consulted: keywords win over identifiers for the same lexeme.
// ---------------------------------------------------------------------------
Token Lexer::lexIdentifierOrKeyword(std::size_t start, SourceLoc loc) {
    while (!atEnd() && isIdentPart(peek())) advance();
    Token t = make(TokenKind::Identifier, start, loc);
    t.kind = lookupKeyword(t.lexeme);
    if (t.kind == TokenKind::Identifier && t.lexeme.size() > kMaxNameLength) {
        error(loc, t.length(),
              "identifier is " + std::to_string(t.lexeme.size()) + " characters long; the limit is " +
                  std::to_string(kMaxNameLength));
        t.malformed = true;
    }
    return t;
}

// ---------------------------------------------------------------------------
// Integer literal:  [0-9]+   (decimal, value must fit in a signed 64-bit integer)
// A sign is never part of the literal: "x-1" must lex as IDENT MINUS INT_LIT,
// so negative numbers are written with the unary minus operator.
// Error rule: [0-9]+[a-zA-Z_][a-zA-Z0-9_]* is one malformed literal ("12abc"),
// because it is a longer match than INT_LIT followed by IDENT.
// ---------------------------------------------------------------------------
Token Lexer::lexNumber(std::size_t start, SourceLoc loc) {
    while (!atEnd() && isDigit(peek())) advance();
    const std::size_t digitsEnd = pos_;
    bool badSuffix = false;
    if (!atEnd() && isIdentStart(peek())) {
        badSuffix = true;
        while (!atEnd() && isIdentPart(peek())) advance();
    }
    Token t = make(TokenKind::IntegerLiteral, start, loc);

    if (badSuffix) {
        error(loc, t.length(),
              "invalid integer literal '" + t.lexeme + "' (identifiers cannot start with a digit)");
        t.malformed = true;
    }

    // Compute the value with an explicit overflow check.
    constexpr uint64_t kMax = static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
    uint64_t value = 0;
    bool overflow = false;
    for (std::size_t i = start; i < digitsEnd; ++i) {
        uint64_t d = static_cast<uint64_t>(text_[i] - '0');
        if (value > (kMax - d) / 10) {
            overflow = true;
            break;
        }
        value = value * 10 + d;
    }
    if (overflow) {
        if (!badSuffix) {
            error(loc, t.length(),
                  "integer literal '" + t.lexeme + "' does not fit in a 64-bit signed integer");
        }
        t.malformed = true;
        value = 0;
    }
    t.intValue = static_cast<int64_t>(value);
    return t;
}

// ---------------------------------------------------------------------------
// Escapes (Thain B.3): \n is linefeed, \0 is null, and a backslash before
// any other character yields that character ('\'' is a quote, '\\' a backslash).
// ---------------------------------------------------------------------------
char Lexer::readEscape(SourceLoc backslashLoc) {
    unsigned char c = advance();
    switch (c) {
        case 'n': return '\n';
        case '0': return '\0';
        case '\\':
        case '\'':
        case '"': return static_cast<char>(c);
        default:
            if (isLetter(c)) {
                // Not an error, but almost certainly not what a C programmer meant.
                diags_.warning(Phase::Lexical, backslashLoc, 2,
                               std::string("escape '\\") + static_cast<char>(c) + "' is just the letter '" +
                                   static_cast<char>(c) + "' in B-Minor (only \\n and \\0 are special)");
            }
            return static_cast<char>(c);
    }
}

// ---------------------------------------------------------------------------
// Char literal:  '([^'\\\n] | \\[^\n])'
// ---------------------------------------------------------------------------
Token Lexer::lexCharLiteral(std::size_t start, SourceLoc loc) {
    advance();  // opening quote

    auto finish = [&](bool malformed) {
        Token t = make(TokenKind::CharLiteral, start, loc);
        t.malformed = malformed;
        return t;
    };

    if (atEnd() || peek() == '\n') {
        error(loc, 1, "unterminated character literal");
        return finish(true);
    }
    if (peek() == '\'') {
        advance();
        error(loc, 2, "empty character literal");
        return finish(true);
    }

    int64_t value = 0;
    bool bad = false;
    if (peek() == '\\') {
        SourceLoc bs = here();
        advance();
        if (atEnd() || peek() == '\n') {
            error(loc, static_cast<uint32_t>(pos_ - start), "unterminated character literal");
            return finish(true);
        }
        value = static_cast<unsigned char>(readEscape(bs));
    } else {
        SourceLoc cl = here();
        unsigned char c = peek();
        std::size_t n = utf8SequenceLength(c);
        if (c >= 0x80) {
            for (std::size_t i = 0; i < n && !atEnd(); ++i) advance();
            error(cl, static_cast<uint32_t>(n), "a B-Minor char must be a single 8-bit ASCII character");
            bad = true;
        } else {
            advance();
            value = c;
        }
    }

    if (peek() == '\'') {
        advance();
        Token t = finish(bad);
        t.intValue = value;
        return t;
    }

    // No closing quote right after one character. If a quote appears later on
    // the same line (before any ';'), treat everything up to it as one bad
    // literal like 'ab'; otherwise report it as unterminated and stop here so
    // the rest of the line is still lexed normally.
    std::size_t scan = pos_;
    while (scan < text_.size() && text_[scan] != '\n' && text_[scan] != '\'' && text_[scan] != ';') ++scan;
    if (scan < text_.size() && text_[scan] == '\'') {
        while (pos_ <= scan) advance();
        error(loc, static_cast<uint32_t>(pos_ - start),
              "character literal must contain exactly one character (use a string for more)");
        return finish(true);
    }
    error(loc, static_cast<uint32_t>(pos_ - start), "unterminated character literal (missing closing ')");
    return finish(true);
}

// ---------------------------------------------------------------------------
// String literal:  "([^"\\\n] | \\[^\n])*"
// A string may not span lines. When a line ends before the closing quote the
// token stops at the end of the line, an error is reported, and lexing
// continues on the next line.
// ---------------------------------------------------------------------------
Token Lexer::lexStringLiteral(std::size_t start, SourceLoc loc) {
    advance();  // opening quote
    std::string value;
    bool terminated = false;
    while (!atEnd()) {
        unsigned char c = peek();
        if (c == '"') {
            advance();
            terminated = true;
            break;
        }
        if (c == '\n') break;
        if (c == '\\') {
            SourceLoc bs = here();
            advance();
            if (atEnd() || peek() == '\n') break;
            value += readEscape(bs);
            continue;
        }
        value += static_cast<char>(advance());
    }

    // Do not include a trailing '\r' of a CRLF line in an unterminated string.
    if (!terminated && pos_ > start + 1 && text_[pos_ - 1] == '\r') {
        --pos_;
        --column_;
        value.pop_back();
    }

    Token t = make(TokenKind::StringLiteral, start, loc);
    t.strValue = std::move(value);
    if (!terminated) {
        error(loc, t.length(), "unterminated string literal (strings cannot span lines)");
        t.malformed = true;
    } else if (t.strValue.size() > kMaxNameLength) {
        error(loc, t.length(),
              "string literal is " + std::to_string(t.strValue.size()) + " characters long; the limit is " +
                  std::to_string(kMaxNameLength));
        t.malformed = true;
    }
    return t;
}

// Line comment:  //[^\n]*
Token Lexer::lexLineComment(std::size_t start, SourceLoc loc) {
    while (!atEnd() && peek() != '\n') advance();
    std::size_t end = pos_;
    if (end > start && text_[end - 1] == '\r') {
        // keep CR out of the lexeme; it is whitespace
        Token t = make(TokenKind::LineComment, start, loc);
        t.lexeme.pop_back();
        return t;
    }
    return make(TokenKind::LineComment, start, loc);
}

// Block comment:  /\*([^*]|\*+[^*/])*\*+/     (not nested)
Token Lexer::lexBlockComment(std::size_t start, SourceLoc loc) {
    advance();  // '/'
    advance();  // '*'
    while (!atEnd()) {
        if (peek() == '*' && peek(1) == '/') {
            advance();
            advance();
            return make(TokenKind::BlockComment, start, loc);
        }
        advance();
    }
    Token t = make(TokenKind::BlockComment, start, loc);
    t.malformed = true;
    error(loc, 2, "unterminated block comment (missing '*/')");
    return t;
}

// Any character that cannot start a token. One INVALID token is produced per
// character (a whole UTF-8 sequence counts as one character).
Token Lexer::lexInvalid(std::size_t start, SourceLoc loc, const char* hint) {
    std::size_t n = utf8SequenceLength(peek());
    for (std::size_t i = 0; i < n && !atEnd(); ++i) advance();
    Token t = make(TokenKind::Invalid, start, loc);
    t.malformed = true;
    std::string msg = "unexpected " + describeChar(t.lexeme);
    if (hint) {
        msg += "; ";
        msg += hint;
    } else if (n > 1) {
        msg += " (non-ASCII text is only allowed in comments and strings)";
    }
    error(loc, t.length(), msg);
    return t;
}

std::vector<Token> withoutTrivia(const std::vector<Token>& tokens) {
    std::vector<Token> out;
    out.reserve(tokens.size());
    for (const Token& t : tokens) {
        if (!t.isTrivia()) out.push_back(t);
    }
    return out;
}

}  // namespace bminor

#include <iomanip>
#include <ostream>

namespace bminor {

void dumpTokens(std::ostream& os, const std::vector<Token>& tokens) {
    os << std::left << std::setw(10) << "LOC" << std::setw(12) << "CATEGORY" << std::setw(15) << "KIND"
       << "LEXEME\n";
    for (const Token& t : tokens) {
        std::string lexeme = escapeForDisplay(t.lexeme);
        if (lexeme.size() > 40) lexeme = lexeme.substr(0, 37) + "...";
        os << std::left << std::setw(10) << t.loc.shortStr() << std::setw(12) << categoryName(categoryOf(t.kind))
           << std::setw(15) << tokenKindName(t.kind) << lexeme;
        if (t.kind == TokenKind::IntegerLiteral && !t.malformed) os << "    value=" << t.intValue;
        if (t.kind == TokenKind::CharLiteral && !t.malformed) os << "    value=" << t.intValue;
        if (t.kind == TokenKind::StringLiteral && !t.malformed)
            os << "    value=\"" << escapeForDisplay(t.strValue) << "\"";
        if (t.malformed) os << "    <error>";
        os << '\n';
    }
}

}  // namespace bminor
