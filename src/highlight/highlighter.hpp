// highlighter.hpp - AST-based syntax highlighting for B-Minor.
//
// Highlighting works in three layers:
//  1. Token layer: every token gets a base class from its kind
//     (keyword, type name, literal, operator, comment, ...).
//  2. AST layer: identifiers are refined using the role of the AST node that
//     owns them. A token stream alone cannot tell "f" in "f(x)" (a function)
//     from "f" in "f + 1" (a variable); the AST can: the first is the callee
//     of a CallExpr, the second an Identifier expression.
//  3. Diagnostic layer: tokens touched by a lexical or syntax error (or
//     warning) are marked so renderers can underline them, with the message
//     available as a tooltip.
//
// Renderers (ANSI, HTML) only consume the resulting list of Highlight spans.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "lexer/token.hpp"

namespace bminor {

enum class HighlightClass : uint8_t {
    Keyword,       ///< if else for return print function while
    TypeName,      ///< integer boolean char string void array
    Variable,      ///< use of a variable (also the fallback for identifiers outside the AST)
    VariableDecl,  ///< variable or parameter name where it is declared
    Function,      ///< function name at a call site
    FunctionDecl,  ///< function name where it is declared/defined
    Number,        ///< integer literal
    String,        ///< string literal
    Char,          ///< character literal
    Boolean,       ///< true / false
    Operator,      ///< + - * / % ^ ! < <= ... = ++ --
    Delimiter,     ///< ( ) [ ] { } , ; :
    Comment,       ///< // ... and /* ... */
    Invalid,       ///< INVALID token (character that is not part of B-Minor)
};

const char* highlightClassName(HighlightClass c);  ///< e.g. "FunctionDecl"

enum class Mark : uint8_t { None, Warning, Error };

/// One highlighted token: a byte range of the source plus its class.
struct Highlight {
    uint32_t offset = 0;
    uint32_t length = 0;
    HighlightClass cls = HighlightClass::Variable;
    Mark mark = Mark::None;
    std::string message;  ///< diagnostic text for marked tokens (tooltip)
};

/// Computes the highlight spans for a file.
///  tokens  - full lexer output, comments included
///  program - AST produced by the parser (may be partial after errors, or null)
///  diags   - diagnostics from all phases so far
std::vector<Highlight> computeHighlights(const std::vector<Token>& tokens, ast::Program* program,
                                         const DiagnosticEngine& diags);

/// Walks the whole source text in order as a sequence of pieces: either a
/// highlighted token (hl != nullptr) or the text between two tokens
/// (hl == nullptr: whitespace, a skipped byte order mark). Concatenating the
/// pieces always reproduces the original text exactly.
void walkSource(std::string_view text, const std::vector<Highlight>& highlights,
                const std::function<void(std::string_view piece, const Highlight* hl)>& fn);

}  // namespace bminor
