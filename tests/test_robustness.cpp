// Robustness tests: the front-end must never crash, hang or throw, whatever
// the input. Inputs are generated from a fixed seed, so failures reproduce.
#include <random>

#include "highlight/ansi_renderer.hpp"
#include "highlight/highlighter.hpp"
#include "highlight/html_renderer.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace bminor;

namespace {

// Runs every phase and checks the basic invariants.
void runAll(const std::string& text) {
    auto r = testhelp::parse(text);
    CHECK(r->program != nullptr);
    CHECK(!r->tokens.empty() && r->tokens.back().is(TokenKind::EndOfFile));
    // Tokens are ordered and do not overlap.
    uint32_t pos = 0;
    for (const auto& t : r->tokens) {
        CHECK(t.loc.offset >= pos);
        pos = t.endOffset();
    }
    auto hl = computeHighlights(r->tokens, r->program.get(), r->diags);
    std::string ansi = stripAnsi(renderAnsi(*r->source, hl));
    std::string expected = text;
    if (expected.empty() || expected.back() != '\n') expected += '\n';
    CHECK(ansi == expected);
    std::string html = renderHtml(*r->source, hl, r->diags);
    CHECK(html.find("</html>") != std::string::npos);
}

}  // namespace

TEST(robust_random_bytes) {
    std::mt19937 rng(12345);
    std::uniform_int_distribution<int> byte(0, 255), len(0, 400);
    for (int i = 0; i < 300; ++i) {
        std::string s(static_cast<std::size_t>(len(rng)), '\0');
        for (char& c : s) c = static_cast<char>(byte(rng));
        runAll(s);
    }
}

TEST(robust_random_token_soup) {
    // Random sequences of real B-Minor fragments hit many more parser paths
    // than random bytes do.
    const char* pieces[] = {"x", "f", "a", ":", ";", ",", "(", ")", "[", "]", "{", "}", "=", "==", "+",
                            "-", "*", "/", "%", "^", "!", "&&", "||", "<", "<=", "++", "--", "1", "42",
                            "'c'", "\"s\"", "true", "false", "integer", "boolean", "char", "string",
                            "void", "array", "function", "if", "else", "for", "while", "print",
                            "return", "// c\n", "/* c */", "\n", " ", "@", "\"open", "'", "/*"};
    const std::size_t n = sizeof(pieces) / sizeof(pieces[0]);
    std::mt19937 rng(2026);
    std::uniform_int_distribution<std::size_t> pick(0, n - 1), len(0, 120);
    for (int i = 0; i < 2000; ++i) {
        std::string s;
        std::size_t k = len(rng);
        for (std::size_t j = 0; j < k; ++j) {
            s += pieces[pick(rng)];
            s += ' ';
        }
        runAll(s);
    }
}

TEST(robust_mutated_valid_program) {
    // Delete or duplicate single characters of a valid program.
    const std::string base =
        "f: function integer (n: integer, a: array [] integer) = {\n"
        "  i: integer; s: string = \"x\\n\";\n"
        "  for (i = 0; i < n; i++) { if (a[i] > 0) print a[i], '\\n'; else return -1; }\n"
        "  return f(n - 1, a) ^ 2 % 3;\n"
        "}\n";
    for (std::size_t i = 0; i < base.size(); ++i) {
        runAll(base.substr(0, i) + base.substr(i + 1));          // deletion
        runAll(base.substr(0, i) + base[i] + base.substr(i));    // duplication
    }
}

TEST(robust_pathological_inputs) {
    runAll(std::string(100000, '{'));
    runAll(std::string(100000, '}'));
    runAll(std::string(50000, '-') + "1");
    runAll("x: integer = " + std::string(100000, '!') + "a;");
    runAll(std::string(10000, '"'));
    runAll(std::string(10000, '\''));
    runAll("/*" + std::string(100000, '*'));
    runAll(std::string("\0\0\0", 3));
}
