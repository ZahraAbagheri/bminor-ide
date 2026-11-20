#include "highlight/ansi_renderer.hpp"

#include <cstdio>

namespace bminor {

namespace {
constexpr const char* kReset = "\x1b[0m";
// Underline styles. "4:3" is a curly underline and "58;5;N" sets the underline
// color; terminals that do not support them fall back to a plain underline.
constexpr const char* kErrorUnderline256 = "\x1b[4:3m\x1b[58;5;196m";
constexpr const char* kWarningUnderline256 = "\x1b[4:3m\x1b[58;5;214m";
constexpr const char* kErrorUnderline16 = "\x1b[4;31m";   // red + underline
constexpr const char* kWarningUnderline16 = "\x1b[4;33m"; // yellow + underline
constexpr const char* kGutter256 = "\x1b[38;5;240m";
constexpr const char* kGutter16 = "\x1b[90m";
}  // namespace

// Colors follow the table "Suggested syntax-highlighting categories" of the spec.
const char* ansiStyle(HighlightClass c, AnsiPalette p) {
    const bool x = (p == AnsiPalette::Xterm256);
    switch (c) {
        case HighlightClass::Keyword: return x ? "\x1b[1;38;5;33m" : "\x1b[1;34m";        // bold blue
        case HighlightClass::TypeName: return x ? "\x1b[38;5;44m" : "\x1b[36m";           // teal / cyan
        case HighlightClass::Variable: return "";                                          // default
        case HighlightClass::VariableDecl: return "\x1b[1m";                               // default, bold
        case HighlightClass::Function: return x ? "\x1b[38;5;220m" : "\x1b[33m";          // yellow / gold
        case HighlightClass::FunctionDecl: return x ? "\x1b[1;38;5;220m" : "\x1b[1;33m";  // bold gold
        case HighlightClass::Number: return x ? "\x1b[38;5;208m" : "\x1b[35m";            // orange (16: magenta)
        case HighlightClass::Boolean: return x ? "\x1b[38;5;208m" : "\x1b[35m";           // orange (16: magenta)
        case HighlightClass::String: return x ? "\x1b[38;5;113m" : "\x1b[32m";            // warm green
        case HighlightClass::Char: return x ? "\x1b[38;5;113m" : "\x1b[32m";              // warm green
        case HighlightClass::Operator: return x ? "\x1b[38;5;250m" : "\x1b[37m";          // light gray
        case HighlightClass::Delimiter: return x ? "\x1b[38;5;246m" : "\x1b[37m";         // gray
        case HighlightClass::Comment: return x ? "\x1b[3;38;5;242m" : "\x1b[2;3m";        // dim gray, italic
        case HighlightClass::Invalid: return "\x1b[1;31m";                                 // bold red
    }
    return "";
}

std::string renderAnsi(const SourceFile& source, const std::vector<Highlight>& highlights,
                       const AnsiOptions& options) {
    std::string out;
    out.reserve(source.text().size() * 2);
    const bool x = options.palette == AnsiPalette::Xterm256;
    const int width = static_cast<int>(std::to_string(source.lineCount()).size());
    uint32_t line = 1;
    std::size_t lastGutter = 0;  // where the most recent line-number prefix starts

    auto gutter = [&]() {
        if (!options.lineNumbers) return;
        lastGutter = out.size();
        char buf[32];
        std::snprintf(buf, sizeof buf, "%*u", width, line);
        out += x ? kGutter256 : kGutter16;
        out += buf;
        out += " │ ";  // box-drawing vertical bar
        out += kReset;
    };

    // Emits text in one style. The style is closed before every newline and
    // reopened after it, so multi-line tokens (block comments) look right even
    // when the output is paged or line numbers are interleaved.
    auto emit = [&](std::string_view text, const std::string& style) {
        std::size_t start = 0;
        while (start <= text.size()) {
            std::size_t nl = text.find('\n', start);
            std::string_view seg = text.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
            if (!seg.empty()) {
                if (!style.empty()) out += style;
                out += seg;
                if (!style.empty()) out += kReset;
            }
            if (nl == std::string_view::npos) break;
            out += '\n';
            ++line;
            gutter();
            start = nl + 1;
        }
    };

    gutter();
    walkSource(source.text(), highlights, [&](std::string_view piece, const Highlight* h) {
        if (!h) {
            emit(piece, "");
            return;
        }
        std::string style = ansiStyle(h->cls, options.palette);
        if (h->mark == Mark::Error) style += x ? kErrorUnderline256 : kErrorUnderline16;
        if (h->mark == Mark::Warning) style += x ? kWarningUnderline256 : kWarningUnderline16;
        emit(piece, style);
    });
    // A final '\n' ends the last line; it does not start a new numbered one.
    const std::string& text = source.text();
    if (options.lineNumbers && !text.empty() && text.back() == '\n') out.resize(lastGutter);
    if (out.empty() || out.back() != '\n') out += '\n';
    return out;
}

std::string stripAnsi(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\x1b' && i + 1 < s.size() && s[i + 1] == '[') {
            std::size_t j = i + 2;
            while (j < s.size() && s[j] != 'm') ++j;
            i = j;
            continue;
        }
        out += s[i];
    }
    return out;
}

}  // namespace bminor
