// ansi_renderer.hpp - colored terminal output using ANSI escape sequences.
#pragma once

#include <string>
#include <vector>

#include "common/source.hpp"
#include "highlight/highlighter.hpp"

namespace bminor {

enum class AnsiPalette {
    Basic16,   ///< the 16 standard colors, works everywhere
    Xterm256,  ///< 256-color palette (orange, gold, ...), the default
};

struct AnsiOptions {
    AnsiPalette palette = AnsiPalette::Xterm256;
    bool lineNumbers = false;
};

/// Escape sequence used for a class (without the error underline).
const char* ansiStyle(HighlightClass c, AnsiPalette palette);

/// Renders the whole file. Removing every "ESC[...m" sequence (and the line
/// number gutter, if enabled) from the result gives back the source exactly.
std::string renderAnsi(const SourceFile& source, const std::vector<Highlight>& highlights,
                       const AnsiOptions& options = {});

/// Removes ANSI SGR escape sequences (used by tests).
std::string stripAnsi(const std::string& s);

}  // namespace bminor
