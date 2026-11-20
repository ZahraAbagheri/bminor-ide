// token.hpp - token kinds and the Token record produced by the lexer.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "common/source.hpp"

namespace bminor {

/// Every kind of token the B-Minor lexer can produce.
/// The X-macro keeps the enum, its printable name and its spelling in sync.
///   X(EnumName, "DUMP_NAME", "spelling")
#define BMINOR_TOKEN_KINDS(X)                          \
    /* special */                                      \
    X(EndOfFile, "EOF", "end of file")                 \
    X(Invalid, "INVALID", "invalid character")         \
    /* names and literals */                           \
    X(Identifier, "IDENT", "identifier")               \
    X(IntegerLiteral, "INT_LIT", "integer literal")    \
    X(CharLiteral, "CHAR_LIT", "character literal")    \
    X(StringLiteral, "STRING_LIT", "string literal")   \
    /* keywords (Thain, Appendix B.2) */               \
    X(KwArray, "KW_ARRAY", "array")                    \
    X(KwBoolean, "KW_BOOLEAN", "boolean")              \
    X(KwChar, "KW_CHAR", "char")                       \
    X(KwElse, "KW_ELSE", "else")                       \
    X(KwFalse, "KW_FALSE", "false")                    \
    X(KwFor, "KW_FOR", "for")                          \
    X(KwFunction, "KW_FUNCTION", "function")           \
    X(KwIf, "KW_IF", "if")                             \
    X(KwInteger, "KW_INTEGER", "integer")              \
    X(KwPrint, "KW_PRINT", "print")                    \
    X(KwReturn, "KW_RETURN", "return")                 \
    X(KwString, "KW_STRING", "string")                 \
    X(KwTrue, "KW_TRUE", "true")                       \
    X(KwVoid, "KW_VOID", "void")                       \
    X(KwWhile, "KW_WHILE", "while")                    \
    /* operators */                                    \
    X(PlusPlus, "INC", "++")                           \
    X(MinusMinus, "DEC", "--")                         \
    X(Plus, "PLUS", "+")                               \
    X(Minus, "MINUS", "-")                             \
    X(Star, "STAR", "*")                               \
    X(Slash, "SLASH", "/")                             \
    X(Percent, "PERCENT", "%")                         \
    X(Caret, "CARET", "^")                             \
    X(Bang, "NOT", "!")                                \
    X(Less, "LT", "<")                                 \
    X(LessEqual, "LE", "<=")                           \
    X(Greater, "GT", ">")                              \
    X(GreaterEqual, "GE", ">=")                        \
    X(EqualEqual, "EQ", "==")                          \
    X(BangEqual, "NE", "!=")                           \
    X(AmpAmp, "AND", "&&")                             \
    X(PipePipe, "OR", "||")                            \
    X(Equal, "ASSIGN", "=")                            \
    /* delimiters */                                   \
    X(LParen, "LPAREN", "(")                           \
    X(RParen, "RPAREN", ")")                           \
    X(LBracket, "LBRACKET", "[")                       \
    X(RBracket, "RBRACKET", "]")                       \
    X(LBrace, "LBRACE", "{")                           \
    X(RBrace, "RBRACE", "}")                           \
    X(Comma, "COMMA", ",")                             \
    X(Semicolon, "SEMICOLON", ";")                     \
    X(Colon, "COLON", ":")                             \
    /* comments (trivia: kept for the highlighter, skipped by the parser) */ \
    X(LineComment, "LINE_COMMENT", "comment")          \
    X(BlockComment, "BLOCK_COMMENT", "comment")

enum class TokenKind : uint8_t {
#define BMINOR_X(name, dump, spelling) name,
    BMINOR_TOKEN_KINDS(BMINOR_X)
#undef BMINOR_X
};

/// Coarse categories, matching the token-category table of the project spec.
enum class TokenCategory : uint8_t {
    Keyword,
    Identifier,
    IntegerLiteral,
    BooleanLiteral,
    CharLiteral,
    StringLiteral,
    Operator,
    Delimiter,
    Comment,
    Invalid,
    EndOfFile,
};

struct Token {
    TokenKind kind = TokenKind::EndOfFile;
    std::string lexeme;     ///< exact source text matched by this token
    SourceLoc loc;          ///< file, line and column of the first character
    int64_t intValue = 0;   ///< IntegerLiteral value, or CharLiteral character code
    std::string strValue;   ///< StringLiteral value after escape processing
    bool malformed = false; ///< the lexer reported an error for this token

    bool is(TokenKind k) const { return kind == k; }
    uint32_t length() const { return static_cast<uint32_t>(lexeme.size()); }
    uint32_t endOffset() const { return loc.offset + length(); }
    bool isTrivia() const { return kind == TokenKind::LineComment || kind == TokenKind::BlockComment; }
};

const char* tokenKindName(TokenKind k);   ///< e.g. "KW_RETURN", "LE"
const char* tokenSpelling(TokenKind k);   ///< e.g. "return", "<=", "identifier"
TokenCategory categoryOf(TokenKind k);
const char* categoryName(TokenCategory c); ///< e.g. "KEYWORD", "OPERATOR"

/// integer, boolean, char, string, void, array: keywords that name types.
bool isTypeKeyword(TokenKind k);

/// Keyword table lookup. Returns TokenKind::Identifier for non-keywords.
/// This is how "keywords before identifiers" priority is implemented.
TokenKind lookupKeyword(std::string_view word);

/// Human readable description for error messages: "';'", "identifier 'x'", "end of file".
std::string describeToken(const Token& t);

/// Makes control characters printable: "\n" -> "\\n", "\t" -> "\\t", ...
std::string escapeForDisplay(std::string_view s);

}  // namespace bminor
