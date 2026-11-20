#include "highlight/highlighter.hpp"

#include <algorithm>
#include <unordered_map>

namespace bminor {

const char* highlightClassName(HighlightClass c) {
    switch (c) {
        case HighlightClass::Keyword: return "Keyword";
        case HighlightClass::TypeName: return "TypeName";
        case HighlightClass::Variable: return "Variable";
        case HighlightClass::VariableDecl: return "VariableDecl";
        case HighlightClass::Function: return "Function";
        case HighlightClass::FunctionDecl: return "FunctionDecl";
        case HighlightClass::Number: return "Number";
        case HighlightClass::String: return "String";
        case HighlightClass::Char: return "Char";
        case HighlightClass::Boolean: return "Boolean";
        case HighlightClass::Operator: return "Operator";
        case HighlightClass::Delimiter: return "Delimiter";
        case HighlightClass::Comment: return "Comment";
        case HighlightClass::Invalid: return "Invalid";
    }
    return "?";
}

namespace {

// Layer 1: class from the token kind alone.
HighlightClass baseClass(const Token& t) {
    switch (categoryOf(t.kind)) {
        case TokenCategory::Keyword: return isTypeKeyword(t.kind) ? HighlightClass::TypeName : HighlightClass::Keyword;
        case TokenCategory::Identifier: return HighlightClass::Variable;
        case TokenCategory::IntegerLiteral: return HighlightClass::Number;
        case TokenCategory::BooleanLiteral: return HighlightClass::Boolean;
        case TokenCategory::CharLiteral: return HighlightClass::Char;
        case TokenCategory::StringLiteral: return HighlightClass::String;
        case TokenCategory::Operator: return HighlightClass::Operator;
        case TokenCategory::Delimiter: return HighlightClass::Delimiter;
        case TokenCategory::Comment: return HighlightClass::Comment;
        case TokenCategory::Invalid:
        case TokenCategory::EndOfFile: return HighlightClass::Invalid;
    }
    return HighlightClass::Variable;
}

// Layer 2: walks the AST and records the role of every identifier, keyed by
// the byte offset of its token.
class IdentifierRoles : public ast::RecursiveVisitor {
public:
    std::unordered_map<uint32_t, HighlightClass> roles;

    using RecursiveVisitor::visit;

    void visit(ast::FuncDecl& n) override {
        roles[n.nameLoc.offset] = HighlightClass::FunctionDecl;
        RecursiveVisitor::visit(n);
    }
    void visit(ast::VarDecl& n) override {
        roles[n.nameLoc.offset] = HighlightClass::VariableDecl;
        RecursiveVisitor::visit(n);
    }
    void visit(ast::Param& n) override {
        roles[n.loc.offset] = HighlightClass::VariableDecl;
        RecursiveVisitor::visit(n);
    }
    void visit(ast::CallExpr& n) override {
        // The callee identifier names a function; arguments are ordinary expressions.
        if (n.callee && n.callee->kind == ast::NodeKind::Identifier) {
            roles[n.callee->loc.offset] = HighlightClass::Function;
        } else {
            walk(n.callee.get());
        }
        for (auto& a : n.args) walk(a.get());
    }
    void visit(ast::Identifier& n) override {
        roles.emplace(n.loc.offset, HighlightClass::Variable);  // never overrides a call
    }
};

// Index of the token a diagnostic belongs to: the token containing its
// offset; otherwise (the diagnostic points into whitespace, e.g. "missing ';'
// after this") the last token before it; otherwise the first token.
std::size_t tokenIndexFor(const std::vector<Highlight>& hls, uint32_t offset) {
    auto it = std::upper_bound(hls.begin(), hls.end(), offset,
                               [](uint32_t off, const Highlight& h) { return off < h.offset; });
    if (it == hls.begin()) return 0;
    return static_cast<std::size_t>(it - hls.begin()) - 1;
}

}  // namespace

std::vector<Highlight> computeHighlights(const std::vector<Token>& tokens, ast::Program* program,
                                         const DiagnosticEngine& diags) {
    std::vector<Highlight> out;
    out.reserve(tokens.size());
    for (const Token& t : tokens) {
        if (t.is(TokenKind::EndOfFile) || t.lexeme.empty()) continue;
        Highlight h;
        h.offset = t.loc.offset;
        h.length = t.length();
        h.cls = baseClass(t);
        out.push_back(std::move(h));
    }

    if (program) {
        IdentifierRoles roles;
        program->accept(roles);
        for (Highlight& h : out) {
            if (h.cls != HighlightClass::Variable) continue;
            auto it = roles.roles.find(h.offset);
            if (it != roles.roles.end()) h.cls = it->second;
        }
    }

    if (!out.empty()) {
        for (const Diagnostic& d : diags.all()) {
            if (d.severity == Severity::Note || !d.loc.valid()) continue;
            Highlight& h = out[tokenIndexFor(out, d.loc.offset)];
            Mark m = d.severity == Severity::Error ? Mark::Error : Mark::Warning;
            if (m > h.mark) h.mark = m;
            if (!h.message.empty()) h.message += '\n';
            h.message += std::string(severityName(d.severity)) + ": " + d.message;
        }
    }
    return out;
}

void walkSource(std::string_view text, const std::vector<Highlight>& highlights,
                const std::function<void(std::string_view, const Highlight*)>& fn) {
    std::size_t pos = 0;
    for (const Highlight& h : highlights) {
        if (h.offset < pos || h.offset + h.length > text.size()) continue;  // defensive
        if (h.offset > pos) fn(text.substr(pos, h.offset - pos), nullptr);
        fn(text.substr(h.offset, h.length), &h);
        pos = h.offset + h.length;
    }
    if (pos < text.size()) fn(text.substr(pos), nullptr);
}

}  // namespace bminor
