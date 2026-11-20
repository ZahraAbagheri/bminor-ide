// Unit tests for the lexer: token kinds, longest match, keyword priority,
// literal values, locations and lexical error handling.
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace bminor;
using testhelp::kinds;
using testhelp::lex;

// ---- keywords and identifiers --------------------------------------------

TEST(lexer_all_keywords) {
    CHECK_EQ(kinds("array boolean char else false for function if integer print return string true void while"),
             std::string("KW_ARRAY KW_BOOLEAN KW_CHAR KW_ELSE KW_FALSE KW_FOR KW_FUNCTION KW_IF KW_INTEGER "
                         "KW_PRINT KW_RETURN KW_STRING KW_TRUE KW_VOID KW_WHILE EOF"));
}

TEST(lexer_keyword_priority_over_identifier) {
    // Same lexeme: keyword wins.  Longer lexeme: maximal munch makes it an identifier.
    CHECK_EQ(kinds("return"), std::string("KW_RETURN EOF"));
    CHECK_EQ(kinds("returnx _return return_ Return iff"), std::string("IDENT IDENT IDENT IDENT IDENT EOF"));
}

TEST(lexer_identifiers) {
    auto r = lex("i x mystr fog123 BigLongName55 _ __x9");
    CHECK_EQ(r->tokens.size(), std::size_t(8));
    for (std::size_t i = 0; i + 1 < r->tokens.size(); ++i) CHECK(r->tokens[i].is(TokenKind::Identifier));
    CHECK_EQ(r->tokens[3].lexeme, std::string("fog123"));
    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(lexer_identifier_length_limit) {
    auto ok = lex(std::string(256, 'a'));
    CHECK_EQ(ok->errors(), std::size_t(0));
    auto bad = lex(std::string(257, 'a'));
    CHECK_EQ(bad->errors(), std::size_t(1));
    CHECK(bad->tokens[0].malformed);
}

// ---- operators: longest match -----------------------------------------------

TEST(lexer_two_char_operators_longest_match) {
    CHECK_EQ(kinds("<= < >= > == = != ! && || ++ + -- -"),
             std::string("LE LT GE GT EQ ASSIGN NE NOT AND OR INC PLUS DEC MINUS EOF"));
    // Without spaces maximal munch decides the split.
    CHECK_EQ(kinds("a<=b"), std::string("IDENT LE IDENT EOF"));
    CHECK_EQ(kinds("x+++y"), std::string("IDENT INC PLUS IDENT EOF"));
    CHECK_EQ(kinds("a===b"), std::string("IDENT EQ ASSIGN IDENT EOF"));
    CHECK_EQ(kinds("!!=x"), std::string("NOT NE IDENT EOF"));
    CHECK_EQ(kinds("x-1"), std::string("IDENT MINUS INT_LIT EOF"));  // the sign is never part of a literal
}

TEST(lexer_single_char_tokens) {
    CHECK_EQ(kinds("* / % ^ ( ) [ ] { } , ; :"),
             std::string("STAR SLASH PERCENT CARET LPAREN RPAREN LBRACKET RBRACKET LBRACE RBRACE COMMA "
                         "SEMICOLON COLON EOF"));
}

// ---- literals ------------------------------------------------------------------

TEST(lexer_integer_values) {
    auto r = lex("0 42 007 9223372036854775807");
    CHECK_EQ(r->tokens[0].intValue, int64_t(0));
    CHECK_EQ(r->tokens[1].intValue, int64_t(42));
    CHECK_EQ(r->tokens[2].intValue, int64_t(7));
    CHECK_EQ(r->tokens[3].intValue, int64_t(9223372036854775807LL));
    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(lexer_integer_overflow_is_an_error) {
    auto r = lex("9223372036854775808");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->tokens[0].is(TokenKind::IntegerLiteral));
    CHECK(r->tokens[0].malformed);
}

TEST(lexer_integer_with_letter_suffix) {
    auto r = lex("12abc + 1");
    CHECK_EQ(r->tokens[0].lexeme, std::string("12abc"));
    CHECK(r->tokens[0].malformed);
    CHECK(r->tokens[1].is(TokenKind::Plus));  // lexing continues
    CHECK_EQ(r->errors(), std::size_t(1));
}

TEST(lexer_char_literals_and_escapes) {
    auto r = lex(R"('a' '\n' '\0' '\'' '\\' '\q' '"')");
    CHECK_EQ(r->tokens[0].intValue, int64_t('a'));
    CHECK_EQ(r->tokens[1].intValue, int64_t(10));
    CHECK_EQ(r->tokens[2].intValue, int64_t(0));
    CHECK_EQ(r->tokens[3].intValue, int64_t('\''));
    CHECK_EQ(r->tokens[4].intValue, int64_t('\\'));
    CHECK_EQ(r->tokens[5].intValue, int64_t('q'));  // backslash + other char = that char
    CHECK_EQ(r->tokens[6].intValue, int64_t('"'));
    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK_EQ(r->diags.warningCount(), std::size_t(1));  // '\q' looks like a C escape
}

TEST(lexer_string_literals_and_escapes) {
    auto r = lex(R"("hello\n" "" "a\"b" "back\\slash" "nul\0")");
    CHECK_EQ(r->tokens[0].strValue, std::string("hello\n"));
    CHECK_EQ(r->tokens[0].lexeme, std::string("\"hello\\n\""));
    CHECK_EQ(r->tokens[1].strValue, std::string(""));
    CHECK_EQ(r->tokens[2].strValue, std::string("a\"b"));
    CHECK_EQ(r->tokens[3].strValue, std::string("back\\slash"));
    CHECK_EQ(r->tokens[4].strValue, std::string("nul\0", 4));
    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(lexer_string_may_contain_utf8) {
    auto r = lex("\"سلام\"");
    CHECK(r->tokens[0].is(TokenKind::StringLiteral));
    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(lexer_string_length_limit) {
    CHECK_EQ(lex("\"" + std::string(256, 'x') + "\"")->errors(), std::size_t(0));
    CHECK_EQ(lex("\"" + std::string(257, 'x') + "\"")->errors(), std::size_t(1));
}

TEST(lexer_booleans_are_keywords_with_literal_category) {
    auto r = lex("true false");
    CHECK(categoryOf(r->tokens[0].kind) == TokenCategory::BooleanLiteral);
    CHECK(categoryOf(r->tokens[1].kind) == TokenCategory::BooleanLiteral);
}

// ---- comments and whitespace ---------------------------------------------------

TEST(lexer_comments_are_tokens) {
    CHECK_EQ(kinds("a // line\nb /* block */ c"), std::string("IDENT LINE_COMMENT IDENT BLOCK_COMMENT IDENT EOF"));
    CHECK_EQ(kinds("/* multi\n line\n comment */"), std::string("BLOCK_COMMENT EOF"));
    CHECK_EQ(kinds("/***/ /* ** / */ a/b"), std::string("BLOCK_COMMENT BLOCK_COMMENT IDENT SLASH IDENT EOF"));
    CHECK_EQ(kinds("// no newline at end"), std::string("LINE_COMMENT EOF"));
    CHECK_EQ(kinds("/* not /* nested */ x"), std::string("BLOCK_COMMENT IDENT EOF"));
}

TEST(lexer_whitespace_and_crlf) {
    auto r = lex("a\r\n\tb  \r\n");
    CHECK_EQ(kinds("a\r\n\tb  \r\n"), std::string("IDENT IDENT EOF"));
    CHECK_EQ(r->tokens[1].loc.line, uint32_t(2));
    CHECK_EQ(r->tokens[1].loc.column, uint32_t(2));  // a tab counts as one column
    auto c = lex("// comment\r\nx");
    CHECK_EQ(c->tokens[0].lexeme, std::string("// comment"));  // CR is not part of the comment
}

// ---- source locations ------------------------------------------------------------

TEST(lexer_locations) {
    auto r = lex("x: integer;\n  y = 10;");
    const auto& t = r->tokens;
    CHECK_EQ(t[0].loc.shortStr(), std::string("1:1"));
    CHECK_EQ(t[1].loc.shortStr(), std::string("1:2"));
    CHECK_EQ(t[2].loc.shortStr(), std::string("1:4"));
    CHECK_EQ(t[3].loc.shortStr(), std::string("1:11"));
    CHECK_EQ(t[4].loc.shortStr(), std::string("2:3"));
    CHECK_EQ(t[6].loc.shortStr(), std::string("2:7"));
    CHECK_EQ(t[6].loc.offset, uint32_t(18));
    CHECK_EQ(t[0].loc.str(), std::string("test.bminor:1:1"));
}

TEST(lexer_columns_count_code_points) {
    // A Persian comment before a token must not shift its column.
    auto r = lex("/* سلام */ x");
    CHECK_EQ(r->tokens[1].loc.column, uint32_t(12));
}

TEST(lexer_lexemes_cover_source) {
    // Tokens plus the whitespace between them reproduce the input exactly.
    std::string src = "f: function integer (a: array [] integer) = { return a[0] ^ 2; } // done\n";
    auto r = lex(src);
    std::string rebuilt;
    std::size_t pos = 0;
    for (const auto& t : r->tokens) {
        rebuilt += src.substr(pos, t.loc.offset - pos);
        rebuilt += t.lexeme;
        pos = t.loc.offset + t.length();
    }
    rebuilt += src.substr(pos);
    CHECK_EQ(rebuilt, src);
}

// ---- lexical errors ------------------------------------------------------------------

TEST(lexer_invalid_characters_continue) {
    auto r = lex("a @ b # $ c");
    CHECK_EQ(kinds("a @ b # $ c"), std::string("IDENT INVALID IDENT INVALID INVALID IDENT EOF"));
    CHECK_EQ(r->errors(), std::size_t(3));
    CHECK_EQ(r->diag(0), std::string("1:3 unexpected character '@'"));
    CHECK_EQ(r->tokens[3].loc.shortStr(), std::string("1:7"));
}

TEST(lexer_single_ampersand_and_pipe) {
    auto r = lex("a & b | c");
    CHECK_EQ(kinds("a & b | c"), std::string("IDENT INVALID IDENT INVALID IDENT EOF"));
    CHECK(r->diag(0).find("did you mean '&&'") != std::string::npos);
}

TEST(lexer_non_ascii_outside_strings_is_one_invalid_token) {
    auto r = lex("x = آب;");
    CHECK_EQ(kinds("x = آب;"), std::string("IDENT ASSIGN INVALID INVALID SEMICOLON EOF"));
    CHECK_EQ(r->tokens[2].lexeme, std::string("آ"));
    CHECK_EQ(r->tokens[4].loc.column, uint32_t(7));
}

TEST(lexer_unterminated_string) {
    auto r = lex("s = \"abc;\nx = 1;");
    CHECK(r->tokens[2].is(TokenKind::StringLiteral));
    CHECK(r->tokens[2].malformed);
    CHECK_EQ(r->tokens[2].lexeme, std::string("\"abc;"));  // stops at the end of the line
    CHECK(r->tokens[3].is(TokenKind::Identifier));        // the next line is lexed normally
    CHECK_EQ(r->tokens[3].loc.line, uint32_t(2));
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("unterminated string") != std::string::npos);
}

TEST(lexer_unterminated_block_comment) {
    auto r = lex("x /* never\n closed");
    CHECK_EQ(kinds("x /* never\n closed"), std::string("IDENT BLOCK_COMMENT EOF"));
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK_EQ(r->diag(0), std::string("1:3 unterminated block comment (missing '*/')"));
}

TEST(lexer_bad_char_literals) {
    CHECK_EQ(lex("''")->diag(0), std::string("1:1 empty character literal"));
    CHECK(lex("'ab'")->diag(0).find("exactly one character") != std::string::npos);
    auto r = lex("c = 'x;");
    CHECK(r->diag(0).find("unterminated character literal") != std::string::npos);
    CHECK(r->tokens.back().is(TokenKind::EndOfFile));
    CHECK(r->tokens[3].is(TokenKind::Semicolon));  // ';' is still a token
    CHECK_EQ(lex("'\xD8\xA2'")->errors(), std::size_t(1));  // non-ASCII char literal
}

TEST(lexer_byte_order_mark_is_skipped) {
    auto r = lex("\xEF\xBB\xBFx");
    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK(r->tokens[0].is(TokenKind::Identifier));
}

TEST(lexer_empty_input) {
    CHECK_EQ(kinds(""), std::string("EOF"));
    CHECK_EQ(kinds("   \n\t  "), std::string("EOF"));
}
