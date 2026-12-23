// diagnostics.hpp - collecting and printing compiler diagnostics.
//
// No phase ever aborts on an error: the lexer and the parser report into a
// DiagnosticEngine and keep going. The driver prints everything at the end.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

#include "common/source.hpp"

namespace bminor {

enum class Severity { Note, Info, Warning, Error };
enum class Phase { Lexical, Syntax, Semantic, Driver };

const char* severityName(Severity s);
const char* phaseName(Phase p);

struct Diagnostic {
    struct Note {
        SourceLoc loc;
        std::string message;
    };

    Severity severity = Severity::Error;
    Phase phase = Phase::Driver;
    SourceLoc loc;
    uint32_t length = 1;  // number of bytes to underline, starting at loc
    std::string message;
    std::vector<Note> notes;
};

class DiagnosticEngine {
public:
    /// After this many errors further errors are counted but not stored,
    /// so a binary file fed to the tool does not produce megabytes of output.
    static constexpr std::size_t kMaxStoredErrors = 200;

    void report(Severity sev, Phase phase, SourceLoc loc, uint32_t length, std::string message);
    void error(Phase phase, SourceLoc loc, uint32_t length, std::string message) {
        report(Severity::Error, phase, loc, length, std::move(message));
    }
    void warning(Phase phase, SourceLoc loc, uint32_t length, std::string message) {
        report(Severity::Warning, phase, loc, length, std::move(message));
    }
    void info(Phase phase, SourceLoc loc, uint32_t length, std::string message) {
        report(Severity::Info, phase, loc, length, std::move(message));
    }
    void printJson(std::ostream& os) const;
    /// Attaches a note ("opened here", ...) to the most recently stored diagnostic.
    void addNote(SourceLoc loc, std::string message);

    const std::vector<Diagnostic>& all() const { return diags_; }
    /// Orders diagnostics by position in the file (stable: equal positions keep
    /// their reporting order). Phases run one after another, so without this
    /// all lexical errors would be listed before the first syntax error.
    void sortByLocation();
    std::size_t errorCount() const { return errors_; }
    std::size_t warningCount() const { return warnings_; }
    bool hasErrors() const { return errors_ > 0; }

    /// Prints every diagnostic in clang style, followed by a summary line.
    void print(std::ostream& os, bool color) const;

private:
    std::vector<Diagnostic> diags_;
    std::size_t errors_ = 0;
    std::size_t warnings_ = 0;
    bool lastDropped_ = false;
};

/// Formats one diagnostic:
///   file:3:7: error: [syntax] expected ';' after expression
///       3 |   x = 5
///         |        ^
std::string formatDiagnostic(const Diagnostic& d, bool color);

}  // namespace bminor
