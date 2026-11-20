#include "lexer/token.hpp"

#include <cstdio>
#include <unordered_map>

namespace bminor {

const char* tokenKindName(TokenKind k) {
    switch (k) {
#define BMINOR_X(name, dump, spelling) \
    case TokenKind::name: return dump;
        BMINOR_TOKEN_KINDS(BMINOR_X)
#undef BMINOR_X
    }
    return "?";
}

const char* tokenSpelling(TokenKind k) {
    switch (k) {
#define BMINOR_X(name, dump, spelling) \
    case TokenKind::name: return spelling;
        BMINOR_TOKEN_KINDS(BMINOR_X)
#undef BMINOR_X
    }
    return "?";
}

TokenCategory categoryOf(TokenKind k) {
    switch (k) {
        case TokenKind::EndOfFile: return TokenCategory::EndOfFile;
        case TokenKind::Invalid: return TokenCategory::Invalid;
        case TokenKind::Identifier: return TokenCategory::Identifier;
        case TokenKind::IntegerLiteral: return TokenCategory::IntegerLiteral;
        case TokenKind::CharLiteral: return TokenCategory::CharLiteral;
        case TokenKind::StringLiteral: return TokenCategory::StringLiteral;
        case TokenKind::KwTrue:
        case TokenKind::KwFalse: return TokenCategory::BooleanLiteral;
        case TokenKind::KwArray:
        case TokenKind::KwBoolean:
        case TokenKind::KwChar:
        case TokenKind::KwElse:
        case TokenKind::KwFor:
        case TokenKind::KwFunction:
        case TokenKind::KwIf:
        case TokenKind::KwInteger:
        case TokenKind::KwPrint:
        case TokenKind::KwReturn:
        case TokenKind::KwString:
        case TokenKind::KwVoid:
        case TokenKind::KwWhile: return TokenCategory::Keyword;
        case TokenKind::LParen:
        case TokenKind::RParen:
        case TokenKind::LBracket:
        case TokenKind::RBracket:
        case TokenKind::LBrace:
        case TokenKind::RBrace:
        case TokenKind::Comma:
        case TokenKind::Semicolon:
        case TokenKind::Colon: return TokenCategory::Delimiter;
        case TokenKind::LineComment:
        case TokenKind::BlockComment: return TokenCategory::Comment;
        default: return TokenCategory::Operator;
    }
}

const char* categoryName(TokenCategory c) {
    switch (c) {
        case TokenCategory::Keyword: return "KEYWORD";
        case TokenCategory::Identifier: return "IDENT";
        case TokenCategory::IntegerLiteral: return "INT_LIT";
        case TokenCategory::BooleanLiteral: return "BOOL_LIT";
        case TokenCategory::CharLiteral: return "CHAR_LIT";
        case TokenCategory::StringLiteral: return "STRING_LIT";
        case TokenCategory::Operator: return "OPERATOR";
        case TokenCategory::Delimiter: return "DELIMITER";
        case TokenCategory::Comment: return "COMMENT";
        case TokenCategory::Invalid: return "INVALID";
        case TokenCategory::EndOfFile: return "EOF";
    }
    return "?";
}

bool isTypeKeyword(TokenKind k) {
    switch (k) {
        case TokenKind::KwInteger:
        case TokenKind::KwBoolean:
        case TokenKind::KwChar:
        case TokenKind::KwString:
        case TokenKind::KwVoid:
        case TokenKind::KwArray: return true;
        default: return false;
    }
}

TokenKind lookupKeyword(std::string_view word) {
    static const std::unordered_map<std::string_view, TokenKind> kKeywords = {
        {"array", TokenKind::KwArray},     {"boolean", TokenKind::KwBoolean},
        {"char", TokenKind::KwChar},       {"else", TokenKind::KwElse},
        {"false", TokenKind::KwFalse},     {"for", TokenKind::KwFor},
        {"function", TokenKind::KwFunction}, {"if", TokenKind::KwIf},
        {"integer", TokenKind::KwInteger}, {"print", TokenKind::KwPrint},
        {"return", TokenKind::KwReturn},   {"string", TokenKind::KwString},
        {"true", TokenKind::KwTrue},       {"void", TokenKind::KwVoid},
        {"while", TokenKind::KwWhile},
    };
    auto it = kKeywords.find(word);
    return it == kKeywords.end() ? TokenKind::Identifier : it->second;
}

std::string escapeForDisplay(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\0': out += "\\0"; break;
            default:
                if (c < 0x20 || c == 0x7f) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\x%02X", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string describeToken(const Token& t) {
    switch (t.kind) {
        case TokenKind::EndOfFile: return "end of file";
        case TokenKind::Identifier: return "identifier '" + t.lexeme + "'";
        case TokenKind::IntegerLiteral:
        case TokenKind::CharLiteral:
        case TokenKind::StringLiteral: {
            std::string text = escapeForDisplay(t.lexeme);
            if (text.size() > 24) text = text.substr(0, 21) + "...";
            return std::string(tokenSpelling(t.kind)) + " " + text;
        }
        default: return "'" + escapeForDisplay(t.lexeme) + "'";
    }
}

}  // namespace bminor
