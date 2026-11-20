// html_renderer.hpp - standalone HTML/CSS output.
//
// Produces one self-contained .html file: an embedded stylesheet, a <pre>
// block with <span class="..."> elements per token, a list of diagnostics
// that links to line anchors (#L12), and a color legend. No JavaScript is
// used; error messages are shown as native tooltips (title attribute).
#pragma once

#include <string>
#include <vector>

#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "highlight/highlighter.hpp"

namespace bminor {

struct HtmlOptions {
    bool lineNumbers = true;
    bool includeDiagnostics = true;
    bool includeLegend = true;
};

/// CSS class list for a highlight class, e.g. "kw", "fn decl", "lit num".
const char* htmlClass(HighlightClass c);

std::string renderHtml(const SourceFile& source, const std::vector<Highlight>& highlights,
                       const DiagnosticEngine& diags, const HtmlOptions& options = {});

/// Escapes &, <, > and " for use in HTML text and attribute values.
std::string htmlEscape(std::string_view s);

}  // namespace bminor
