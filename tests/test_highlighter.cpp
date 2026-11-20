// Unit tests for the AST-based highlighter and the ANSI / HTML renderers.
#include <regex>

#include "highlight/ansi_renderer.hpp"
#include "highlight/highlighter.hpp"
#include "highlight/html_renderer.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace bminor;

namespace {

struct Highlighted {
    std::unique_ptr<testhelp::Result> r;
    std::vector<Highlight> hl;

    /// Class of the n-th occurrence (0-based) of `lexeme` in the source.
    std::string classOf(const std::string& lexeme, int occurrence = 0) const {
        const std::string& text = r->source->text();
        for (const auto& h : hl) {
            if (text.compare(h.offset, h.length, lexeme) == 0 && h.length == lexeme.size()) {
                if (occurrence-- == 0) return highlightClassName(h.cls);
            }
        }
        return "<not found>";
    }
    Mark markOf(const std::string& lexeme) const {
        const std::string& text = r->source->text();
        for (const auto& h : hl) {
            if (text.compare(h.offset, h.length, lexeme) == 0 && h.length == lexeme.size()) return h.mark;
        }
        return Mark::None;
    }
};

Highlighted highlight(const std::string& text) {
    Highlighted h;
    h.r = testhelp::parse(text);
    h.hl = computeHighlights(h.r->tokens, h.r->program.get(), h.r->diags);
    return h;
}

std::string htmlCodeToText(const std::string& html) {
    // Text inside <code>...</code>, one line per .line span, tags removed, entities decoded.
    auto b = html.find("<code>"), e = html.find("</code>");
    std::string code = html.substr(b + 6, e - b - 6);
    code = std::regex_replace(code, std::regex("<span class=\"line\" id=\"L[0-9]+\">"), "\n");
    code = std::regex_replace(code, std::regex("<[^>]*>"), "");
    code = std::regex_replace(code, std::regex("&lt;"), "<");
    code = std::regex_replace(code, std::regex("&gt;"), ">");
    code = std::regex_replace(code, std::regex("&quot;"), "\"");
    code = std::regex_replace(code, std::regex("&amp;"), "&");
    return code.empty() ? code : code.substr(1);  // drop the '\n' before line 1
}

const char* kProgram =
    "/* demo */\n"
    "count: integer = 0;\n"
    "square: function integer ( x: integer ) = {\n"
    "    return x * x;\n"
    "}\n"
    "main: function integer () = {\n"
    "    ok: boolean = true;\n"
    "    if ( ok ) count = square(count) + 1;  // call vs variable\n"
    "    print \"done\", '\\n';\n"
    "    return count;\n"
    "}\n";

}  // namespace

TEST(highlight_token_layer) {
    auto h = highlight(kProgram);
    CHECK_EQ(h.classOf("/* demo */"), std::string("Comment"));
    CHECK_EQ(h.classOf("integer"), std::string("TypeName"));
    CHECK_EQ(h.classOf("boolean"), std::string("TypeName"));
    CHECK_EQ(h.classOf("function"), std::string("Keyword"));
    CHECK_EQ(h.classOf("return"), std::string("Keyword"));
    CHECK_EQ(h.classOf("if"), std::string("Keyword"));
    CHECK_EQ(h.classOf("print"), std::string("Keyword"));
    CHECK_EQ(h.classOf("true"), std::string("Boolean"));
    CHECK_EQ(h.classOf("0"), std::string("Number"));
    CHECK_EQ(h.classOf("\"done\""), std::string("String"));
    CHECK_EQ(h.classOf("'\\n'"), std::string("Char"));
    CHECK_EQ(h.classOf("*"), std::string("Operator"));
    CHECK_EQ(h.classOf(";"), std::string("Delimiter"));
}

TEST(highlight_ast_distinguishes_functions_from_variables) {
    auto h = highlight(kProgram);
    CHECK_EQ(h.classOf("square", 0), std::string("FunctionDecl"));  // declaration
    CHECK_EQ(h.classOf("square", 1), std::string("Function"));      // call site
    CHECK_EQ(h.classOf("main"), std::string("FunctionDecl"));
    CHECK_EQ(h.classOf("count", 0), std::string("VariableDecl"));
    CHECK_EQ(h.classOf("count", 1), std::string("Variable"));  // assignment target
    CHECK_EQ(h.classOf("count", 2), std::string("Variable"));  // argument of the call
    CHECK_EQ(h.classOf("x", 0), std::string("VariableDecl"));  // parameter
    CHECK_EQ(h.classOf("x", 1), std::string("Variable"));
    CHECK_EQ(h.classOf("ok", 0), std::string("VariableDecl"));
}

TEST(highlight_same_name_as_function_and_variable) {
    // Only the AST knows that the first use of f is a call and the second is not.
    auto h = highlight("g: function integer (f: integer) = { return f(1) + f; }");
    CHECK_EQ(h.classOf("f", 0), std::string("VariableDecl"));
    CHECK_EQ(h.classOf("f", 1), std::string("Function"));
    CHECK_EQ(h.classOf("f", 2), std::string("Variable"));
}

TEST(highlight_marks_errors) {
    auto h = highlight("x: integer = 5 @ 3;\ny: integer = 1\nz integer;\n");
    CHECK_EQ(h.classOf("@"), std::string("Invalid"));
    CHECK(h.markOf("@") == Mark::Error);
    CHECK(h.markOf("1") == Mark::Error);  // missing ';' is reported right after the '1'
    CHECK(h.markOf("z") == Mark::Error);  // missing ':' is reported right after the 'z'
    CHECK(h.markOf("x") == Mark::None);
    CHECK(h.markOf("integer") == Mark::None);
}

TEST(highlight_marks_warnings) {
    auto h = highlight("s: string = \"a\\tb\";");
    CHECK(h.markOf("\"a\\tb\"") == Mark::Warning);
}

TEST(highlight_works_on_partial_ast) {
    // The function header is broken, yet the call inside main is still recognized.
    auto h = highlight("f: function integer (a integer) = { return a; }\n"
                       "main: function integer () = { return f(2); }\n");
    CHECK_EQ(h.classOf("f", 0), std::string("FunctionDecl"));
    CHECK_EQ(h.classOf("f", 1), std::string("Function"));
}

TEST(ansi_output_reproduces_source) {
    auto h = highlight(kProgram);
    std::string ansi = renderAnsi(*h.r->source, h.hl);
    CHECK(ansi.find("\x1b[1;38;5;33mreturn\x1b[0m") != std::string::npos);  // bold blue keyword
    CHECK(ansi.find("\x1b[38;5;220msquare\x1b[0m") != std::string::npos);   // gold call
    CHECK_EQ(stripAnsi(ansi), std::string(kProgram));
    AnsiOptions basic;
    basic.palette = AnsiPalette::Basic16;
    CHECK_EQ(stripAnsi(renderAnsi(*h.r->source, h.hl, basic)), std::string(kProgram));
}

TEST(ansi_multiline_comment_is_reopened_on_each_line) {
    auto h = highlight("/* a\nb */ x: integer;");
    std::string ansi = renderAnsi(*h.r->source, h.hl);
    std::string style = ansiStyle(HighlightClass::Comment, AnsiPalette::Xterm256);
    CHECK(ansi.find(style + "/* a\x1b[0m\n" + style + "b */") != std::string::npos);
}

TEST(ansi_line_numbers) {
    auto h = highlight("x: integer;\ny: integer;\n");
    AnsiOptions o;
    o.lineNumbers = true;
    std::string plain = stripAnsi(renderAnsi(*h.r->source, h.hl, o));
    CHECK_EQ(plain, std::string("1 \u2502 x: integer;\n2 \u2502 y: integer;\n"));
}

TEST(html_output_structure) {
    auto h = highlight(kProgram);
    std::string html = renderHtml(*h.r->source, h.hl, h.r->diags);
    CHECK(html.rfind("<!DOCTYPE html>", 0) == 0);
    CHECK(html.find("<style>") != std::string::npos);
    CHECK(html.find("<script") == std::string::npos);  // must work without JavaScript
    CHECK(html.find("<pre class=\"bminor numbered\"><code>") != std::string::npos);
    CHECK(html.find("<span class=\"kw\">return</span>") != std::string::npos);
    CHECK(html.find("<span class=\"type\">integer</span>") != std::string::npos);
    CHECK(html.find("<span class=\"fn decl\">square</span>") != std::string::npos);
    CHECK(html.find("<span class=\"fn\">square</span>") != std::string::npos);
    CHECK(html.find("<span class=\"lit num\">0</span>") != std::string::npos);
    CHECK(html.find("<span class=\"lit str\">&quot;done&quot;</span>") != std::string::npos);
    CHECK(html.find("<span class=\"cmt\">/* demo */</span>") != std::string::npos);
}

TEST(html_output_reproduces_source) {
    std::string src = "x: boolean = 1 < 2 && 3 > 2; // <tags> & \"quotes\"\n/* two\nlines */\n";
    auto h = highlight(src);
    std::string html = renderHtml(*h.r->source, h.hl, h.r->diags);
    CHECK_EQ(htmlCodeToText(html), src.substr(0, src.size() - 1));  // final '\n' ends the last line
    CHECK(html.find("&lt;tags&gt; &amp;") != std::string::npos);
}

TEST(html_errors_have_tooltips_and_anchors) {
    auto h = highlight("x: integer = 5 @ 3;\n");
    std::string html = renderHtml(*h.r->source, h.hl, h.r->diags);
    CHECK(html.find("class=\"invalid err\" title=\"error: unexpected character '@'\"") != std::string::npos);
    CHECK(html.find("<a href=\"#L1\">1:16</a>") != std::string::npos);
    CHECK(html.find("id=\"L1\"") != std::string::npos);
}
