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
        case Severity::Note: return kCyan;
    }
    return kBold;
}

// Prints "   12 | <line text>" and a caret line under [loc, loc+length).
void printSnippet(std::ostringstream& out, const SourceLoc& loc, uint32_t length, bool color) {
    if (!loc.file || !loc.valid()) return;
    std::string_view line = loc.file->lineText(loc.line);
    std::string gutter = std::to_string(loc.line);
    std::string pad(gutter.size(), ' ');
    out << "  " << gutter << " | " << line << '\n';
    out << "  " << pad << " | ";

    // Walk to the caret column. Tabs are copied from the original line so the
    // caret lines up in terminals; every other code point becomes one space.
    std::size_t startByte = 0;
    uint32_t col = 1;
    while (startByte < line.size() && col < loc.column) {
        out << (line[startByte] == '\t' ? '\t' : ' ');
        ++startByte;
        while (startByte < line.size() &&
               isUtf8Continuation(static_cast<unsigned char>(line[startByte])))
            ++startByte;
        ++col;
    }
    // Underline `length` bytes, clipped to the end of this line
    // (a multi-line token such as a block comment is underlined on its first line only).
    std::size_t avail = line.size() - startByte;
    std::size_t bytes = std::min<std::size_t>(length, avail);
    uint32_t width = std::max<uint32_t>(1, countCodePoints(line.substr(startByte, bytes)));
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

}  // namespace bminor
