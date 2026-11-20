#include "highlight/html_renderer.hpp"

namespace bminor {

namespace {

constexpr const char* kStyleSheet = R"CSS(
:root {
  --bg: #1e1f22; --panel: #2b2d31; --fg: #dcdfe4; --muted: #8b9098; --border: #3a3d43;
  --kw: #5ea1ff; --type: #3cc8c8; --var: #dcdfe4; --fn: #f2c94c; --num: #ff9f43;
  --str: #9ccc65; --op: #c8ccd2; --punc: #9aa0a8; --cmt: #7c828c; --err: #ff5c5c; --warn: #f0b429;
}
* { box-sizing: border-box; }
body { margin: 0; padding: 24px; background: var(--bg); color: var(--fg);
       font: 14px/1.5 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
header { display: flex; flex-wrap: wrap; align-items: baseline; gap: 12px; margin-bottom: 12px; }
header h1 { font-size: 16px; margin: 0; font-family: ui-monospace, "Cascadia Code", Consolas, monospace; }
header .meta { color: var(--muted); font-size: 13px; }
.badge { padding: 1px 8px; border-radius: 10px; font-size: 12px; background: var(--panel); border: 1px solid var(--border); }
.badge.bad { color: var(--err); border-color: var(--err); }
.badge.ok { color: var(--str); border-color: var(--str); }
pre.bminor { margin: 0; padding: 12px 0; background: var(--panel); border: 1px solid var(--border);
             border-radius: 8px; overflow-x: auto; counter-reset: line;
             font: 13.5px/1.55 ui-monospace, "Cascadia Code", "JetBrains Mono", Consolas, monospace; tab-size: 4; }
pre.bminor code { font: inherit; }
.line { display: block; min-height: 1.55em; padding: 0 16px 0 0; white-space: pre; }
.line:target { background: rgba(94, 161, 255, .12); }
.numbered .line::before { counter-increment: line; content: counter(line);
  display: inline-block; width: 3.5em; padding-right: 1em; margin-right: 1em; text-align: right;
  color: #5c6370; border-right: 1px solid var(--border); user-select: none; -webkit-user-select: none; }
.plain .line { padding-left: 16px; }
/* token classes */
.kw   { color: var(--kw); font-weight: bold; }
.type { color: var(--type); }
.var  { color: var(--var); }
.var.decl { font-weight: bold; }
.fn   { color: var(--fn); }
.fn.decl { font-weight: bold; }
.lit.num, .lit.bool { color: var(--num); }
.lit.str, .lit.chr  { color: var(--str); }
.op   { color: var(--op); }
.punc { color: var(--punc); }
.cmt  { color: var(--cmt); font-style: italic; }
.invalid { color: var(--err); background: rgba(255, 92, 92, .15); }
.err  { text-decoration: underline wavy var(--err); text-decoration-skip-ink: none; text-underline-offset: 3px; cursor: help; }
.warn { text-decoration: underline wavy var(--warn); text-decoration-skip-ink: none; text-underline-offset: 3px; cursor: help; }
/* diagnostics and legend */
section { margin-top: 20px; }
section h2 { font-size: 14px; margin: 0 0 8px; color: var(--muted); font-weight: 600; text-transform: uppercase; letter-spacing: .04em; }
ul.diags { list-style: none; margin: 0; padding: 0; font-family: ui-monospace, Consolas, monospace; font-size: 13px; }
ul.diags li { padding: 6px 10px; border-left: 3px solid var(--err); background: var(--panel); margin-bottom: 4px; border-radius: 0 6px 6px 0; }
ul.diags li.warning { border-left-color: var(--warn); }
ul.diags a { color: var(--kw); text-decoration: none; margin-right: 8px; }
ul.diags .sev { font-weight: bold; color: var(--err); }
ul.diags li.warning .sev { color: var(--warn); }
ul.diags .phase { color: var(--muted); }
table.legend { border-collapse: collapse; font-size: 13px; }
table.legend td { padding: 3px 14px 3px 0; }
table.legend td:first-child { font-family: ui-monospace, Consolas, monospace; min-width: 9em; }
footer { margin-top: 24px; color: var(--muted); font-size: 12px; }
)CSS";

struct LegendRow {
    const char* sample;
    HighlightClass cls;
    const char* meaning;
};

const LegendRow kLegend[] = {
    {"if return", HighlightClass::Keyword, "keyword"},
    {"integer", HighlightClass::TypeName, "type name"},
    {"main", HighlightClass::FunctionDecl, "function (declaration)"},
    {"factorial", HighlightClass::Function, "function (call)"},
    {"count", HighlightClass::VariableDecl, "variable / parameter (declaration)"},
    {"count", HighlightClass::Variable, "variable (use)"},
    {"42", HighlightClass::Number, "integer literal"},
    {"\"text\"", HighlightClass::String, "string literal"},
    {"'c'", HighlightClass::Char, "character literal"},
    {"true", HighlightClass::Boolean, "boolean literal"},
    {"+ <= &&", HighlightClass::Operator, "operator"},
    {"( ) ; ,", HighlightClass::Delimiter, "delimiter"},
    {"// note", HighlightClass::Comment, "comment"},
    {"@", HighlightClass::Invalid, "invalid character"},
};

}  // namespace

const char* htmlClass(HighlightClass c) {
    switch (c) {
        case HighlightClass::Keyword: return "kw";
        case HighlightClass::TypeName: return "type";
        case HighlightClass::Variable: return "var";
        case HighlightClass::VariableDecl: return "var decl";
        case HighlightClass::Function: return "fn";
        case HighlightClass::FunctionDecl: return "fn decl";
        case HighlightClass::Number: return "lit num";
        case HighlightClass::String: return "lit str";
        case HighlightClass::Char: return "lit chr";
        case HighlightClass::Boolean: return "lit bool";
        case HighlightClass::Operator: return "op";
        case HighlightClass::Delimiter: return "punc";
        case HighlightClass::Comment: return "cmt";
        case HighlightClass::Invalid: return "invalid";
    }
    return "";
}

std::string htmlEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\r': break;  // CRLF files: the '\n' already ends the line
            default: out += c;
        }
    }
    return out;
}

std::string renderHtml(const SourceFile& source, const std::vector<Highlight>& highlights,
                       const DiagnosticEngine& diags, const HtmlOptions& options) {
    std::string out;
    out.reserve(source.text().size() * 6 + 8192);
    const std::string title = htmlEscape(source.name());
    const std::string& text = source.text();
    const bool endsWithNewline = !text.empty() && text.back() == '\n';
    // Lines as an editor counts them: a final '\n' does not start a new line.
    const uint32_t lines = text.empty() ? 0 : source.lineCount() - (endsWithNewline ? 1 : 0);

    out += "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n";
    out += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n";
    out += "<meta name=\"generator\" content=\"bminor-ide\">\n";
    out += "<title>" + title + " &#8211; B-Minor</title>\n<style>" + std::string(kStyleSheet) + "</style>\n";
    out += "</head>\n<body>\n<header>\n<h1>" + title + "</h1>\n";
    out += "<span class=\"meta\">" + std::to_string(lines) + " lines &middot; " +
           std::to_string(highlights.size()) + " tokens</span>\n";
    if (diags.errorCount() == 0 && diags.warningCount() == 0) {
        out += "<span class=\"badge ok\">no errors</span>\n";
    } else {
        out += "<span class=\"badge bad\">" + std::to_string(diags.errorCount()) + " error(s), " +
               std::to_string(diags.warningCount()) + " warning(s)</span>\n";
    }
    out += "</header>\n";

    // --- code ---------------------------------------------------------------
    out += std::string("<pre class=\"bminor ") + (options.lineNumbers ? "numbered" : "plain") + "\"><code>";
    uint32_t line = 1;
    std::size_t lastLineStart = 0;
    auto openLine = [&]() {
        lastLineStart = out.size();
        out += "<span class=\"line\" id=\"L" + std::to_string(line) + "\">";
    };
    auto closeLine = [&]() { out += "</span>"; };

    // Writes `text` inside <span open...>, splitting at newlines so every
    // source line stays its own .line element (needed for line numbers and
    // anchors) even inside multi-line block comments.
    auto emit = [&](std::string_view piece, const std::string& openTag) {
        std::size_t start = 0;
        for (;;) {
            std::size_t nl = piece.find('\n', start);
            std::string_view seg = piece.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
            if (!seg.empty()) {
                if (!openTag.empty()) out += openTag;
                out += htmlEscape(seg);
                if (!openTag.empty()) out += "</span>";
            }
            if (nl == std::string_view::npos) break;
            // Each line is a display:block span, so no raw '\n' is written
            // between them (inside <pre> it would render as an extra blank line).
            closeLine();
            ++line;
            openLine();
            start = nl + 1;
        }
    };

    openLine();
    walkSource(source.text(), highlights, [&](std::string_view piece, const Highlight* h) {
        if (!h) {
            emit(piece, "");
            return;
        }
        std::string cls = htmlClass(h->cls);
        if (h->mark == Mark::Error) cls += " err";
        if (h->mark == Mark::Warning) cls += " warn";
        std::string tag = "<span class=\"" + cls + "\"";
        if (!h->message.empty()) tag += " title=\"" + htmlEscape(h->message) + "\"";
        tag += ">";
        emit(piece, tag);
    });
    if (endsWithNewline) {
        out.resize(lastLineStart);  // drop the empty line opened by the final '\n'
    } else {
        closeLine();
    }
    out += "</code></pre>\n";

    // --- diagnostics ----------------------------------------------------------
    if (options.includeDiagnostics && !diags.all().empty()) {
        out += "<section>\n<h2>Diagnostics</h2>\n<ul class=\"diags\">\n";
        for (const Diagnostic& d : diags.all()) {
            out += std::string("<li class=\"") + severityName(d.severity) + "\">";
            if (d.loc.valid()) {
                out += "<a href=\"#L" + std::to_string(d.loc.line) + "\">" + d.loc.shortStr() + "</a>";
            }
            out += std::string("<span class=\"sev\">") + severityName(d.severity) + "</span> ";
            out += std::string("<span class=\"phase\">[") + phaseName(d.phase) + "]</span> ";
            out += htmlEscape(d.message);
            for (const auto& n : d.notes) {
                out += "<br>&nbsp;&nbsp;note: ";
                if (n.loc.valid()) {
                    out += "<a href=\"#L" + std::to_string(n.loc.line) + "\">" + n.loc.shortStr() + "</a>";
                }
                out += htmlEscape(n.message);
            }
            out += "</li>\n";
        }
        out += "</ul>\n</section>\n";
    }

    // --- legend ---------------------------------------------------------------
    if (options.includeLegend) {
        out += "<section>\n<h2>Legend</h2>\n<table class=\"legend\">\n";
        for (const LegendRow& r : kLegend) {
            out += std::string("<tr><td><span class=\"") + htmlClass(r.cls) + "\">" + htmlEscape(r.sample) +
                   "</span></td><td>" + r.meaning + "</td></tr>\n";
        }
        out += "<tr><td><span class=\"var err\">oops</span></td><td>error (hover for the message)</td></tr>\n";
        out += "<tr><td><span class=\"var warn\">hmm</span></td><td>warning</td></tr>\n";
        out += "</table>\n</section>\n";
    }

    out += "<footer>Generated by bminor-ide (phase 1: lexer, parser, AST-based highlighter).</footer>\n";
    out += "</body>\n</html>\n";
    return out;
}

}  // namespace bminor
