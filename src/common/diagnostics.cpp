#include "common/diagnostics.hpp"

#include <algorithm>
#include <ostream>
#include <sstream>

namespace bminor {

namespace {
constexpr const char* kReset = "\x1b[0m";
constexpr const char* kBold = "\x1b[1m";
constexpr const char* kRed = "\x1b[1;31m";
constexpr const char* kMagenta = "\x1b[1;35m";
constexpr const char* kCyan = "\x1b[1;36m";
constexpr const char* kGreen = "\x1b[1;32m";

const char* severityColor(Severity s) {
    switch (s) {
        case Severity::Error: return kRed;
        case Severity::Warning: return kMagenta;
        case Severity::Note: case Severity::Info: return kCyan;
    }
    return kBold;
}

// Byte index of the start of the given 1-based column in `line`.
std::size_t byteOfColumn(std::string_view line, uint32_t column) {
    std::size_t b = 0;
    for (uint32_t col = 1; b < line.size() && col < column; ++col) {
        ++b;
        while (b < line.size() && isUtf8Continuation(static_cast<unsigned char>(line[b]))) ++b;
    }
    return b;
}

// Moves a byte index back to the start of its UTF-8 sequence.
std::size_t alignBack(std::string_view line, std::size_t b) {
    while (b > 0 && b < line.size() && isUtf8Continuation(static_cast<unsigned char>(line[b]))) --b;
    return b;
}

// Prints "   12 | <line text>" and a caret line under [loc, loc+length).
// Very long lines (minified or generated input) are cut to a window around
// the caret so one diagnostic never prints kilobytes of text.
void printSnippet(std::ostringstream& out, const SourceLoc& loc, uint32_t length, bool color) {
    constexpr std::size_t kWindow = 100;
    if (!loc.file || !loc.valid()) return;
    std::string_view full = loc.file->lineText(loc.line);
    std::size_t caret = byteOfColumn(full, loc.column);

    std::size_t ws = 0, we = full.size();
    if (full.size() > kWindow) {
        ws = alignBack(full, caret > kWindow / 2 ? caret - kWindow / 2 : 0);
        we = alignBack(full, std::min(full.size(), ws + kWindow));
    }
    std::string_view line = full.substr(ws, we - ws);
    const char* lead = ws > 0 ? "..." : "";
    const char* tail = we < full.size() ? "..." : "";

    std::string gutter = std::to_string(loc.line);
    std::string pad(gutter.size(), ' ');
    out << "  " << gutter << " | " << lead << line << tail << '\n';
    out << "  " << pad << " | " << (ws > 0 ? "   " : "");

    // Walk to the caret. Tabs are copied from the original line so the caret
    // lines up in terminals; every other code point becomes one space.
    std::size_t rel = caret - ws;
    for (std::size_t b = 0; b < rel && b < line.size(); ++b) {
        unsigned char c = static_cast<unsigned char>(line[b]);
        if (isUtf8Continuation(c)) continue;
        out << (c == '\t' ? '\t' : ' ');
    }
    // Underline `length` bytes, clipped to the visible part of this line
    // (a multi-line token such as a block comment is underlined on its first line only).
    std::size_t avail = rel < line.size() ? line.size() - rel : 0;
    std::size_t bytes = std::min<std::size_t>(length, avail);
    uint32_t width = std::max<uint32_t>(1, countCodePoints(line.substr(std::min(rel, line.size()), bytes)));
    if (color) out << kGreen;
    out << '^';
    for (uint32_t i = 1; i < width; ++i) out << '~';
    if (color) out << kReset;
    out << '\n';
}
}  // namespace

const char* severityName(Severity s) {
    switch (s) {
        case Severity::Note: return "note";
        case Severity::Info: return "info";
        case Severity::Warning: return "warning";
        case Severity::Error: return "error";
    }
    return "?";
}

const char* phaseName(Phase p) {
    switch (p) {
        case Phase::Lexical: return "lexical";
        case Phase::Syntax: return "syntax";
        case Phase::Semantic: return "semantic";
        case Phase::Driver: return "driver";
    }
    return "?";
}

void DiagnosticEngine::report(Severity sev, Phase phase, SourceLoc loc, uint32_t length,
                              std::string message) {
    if (sev == Severity::Error) ++errors_;
    if (sev == Severity::Warning) ++warnings_;
    if (sev == Severity::Error && errors_ > kMaxStoredErrors) {
        lastDropped_ = true;
        return;
    }
    lastDropped_ = false;
    Diagnostic d;
    d.severity = sev;
    d.phase = phase;
    d.loc = loc;
    d.length = length == 0 ? 1 : length;
    d.message = std::move(message);
    diags_.push_back(std::move(d));
}

void DiagnosticEngine::sortByLocation() {
    std::stable_sort(diags_.begin(), diags_.end(), [](const Diagnostic& a, const Diagnostic& b) {
        return a.loc.offset < b.loc.offset;
    });
}

void DiagnosticEngine::addNote(SourceLoc loc, std::string message) {
    if (diags_.empty() || lastDropped_) return;
    diags_.back().notes.push_back({loc, std::move(message)});
}

std::string formatDiagnostic(const Diagnostic& d, bool color) {
    std::ostringstream out;
    if (color) out << kBold;
    out << (d.loc.valid() ? d.loc.str() : std::string("<unknown>")) << ": ";
    if (color) out << severityColor(d.severity);
    out << severityName(d.severity) << ": ";
    if (color) out << kReset << kBold;
    out << '[' << phaseName(d.phase) << "] " << d.message;
    if (color) out << kReset;
    out << '\n';
    printSnippet(out, d.loc, d.length, color);
    for (const auto& n : d.notes) {
        if (color) out << kBold;
        out << (n.loc.valid() ? n.loc.str() : std::string("<unknown>")) << ": ";
        if (color) out << severityColor(Severity::Note);
        out << "note: ";
        if (color) out << kReset;
        out << n.message << '\n';
        printSnippet(out, n.loc, 1, color);
    }
    return out.str();
}

void DiagnosticEngine::print(std::ostream& os, bool color) const {
    for (const auto& d : diags_) os << formatDiagnostic(d, color);
    if (errors_ > kMaxStoredErrors) {
        os << "... " << (errors_ - kMaxStoredErrors) << " more error(s) not shown\n";
    }
    if (errors_ || warnings_) {
        os << errors_ << " error(s), " << warnings_ << " warning(s)\n";
    }
}

namespace {
void jsonString(std::ostream& os, const std::string& value) {
    static const char hex[] = "0123456789abcdef";
    os << '"';
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') os << '\\' << static_cast<char>(c);
        else if (c < 32) os << "\\u00" << hex[c >> 4] << hex[c & 15];
        else os << static_cast<char>(c);
    }
    os << '"';
}
}
void DiagnosticEngine::printJson(std::ostream& os) const {
    os << '[';
    bool first = true;
    for (const auto& d : diags_) {
        if (!first) os << ',';
        first = false;
        os << "{\"severity\":"; jsonString(os, severityName(d.severity));
        os << ",\"phase\":"; jsonString(os, phaseName(d.phase));
        os << ",\"message\":"; jsonString(os, d.message);
        os << ",\"file\":"; jsonString(os, d.loc.file ? d.loc.file->name() : "");
        os << ",\"line\":" << d.loc.line << ",\"column\":" << d.loc.column
           << ",\"length\":" << d.length << '}';
    }
    os << "]\n";
}
}  // namespace bminor
