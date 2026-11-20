// test_helpers.hpp - shared helpers for the unit tests.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

namespace testhelp {

/// Everything produced by running the front-end on a string.
struct Result {
    std::unique_ptr<bminor::SourceFile> source;
    bminor::DiagnosticEngine diags;
    std::vector<bminor::Token> tokens;
    std::unique_ptr<bminor::ast::Program> program;

    std::size_t errors() const { return diags.errorCount(); }
    /// "line:col message" of the i-th diagnostic, or "" if there is none.
    std::string diag(std::size_t i) const {
        if (i >= diags.all().size()) return "";
        const auto& d = diags.all()[i];
        return d.loc.shortStr() + " " + d.message;
    }
};

inline std::unique_ptr<Result> lex(const std::string& text) {
    auto r = std::make_unique<Result>();
    r->source = std::make_unique<bminor::SourceFile>("test.bminor", text);
    bminor::Lexer lexer(*r->source, r->diags);
    r->tokens = lexer.tokenize();
    return r;
}

inline std::unique_ptr<Result> parse(const std::string& text) {
    auto r = lex(text);
    r->program = bminor::parse(r->tokens, r->diags);
    r->diags.sortByLocation();
    return r;
}

/// Token kinds joined by spaces, e.g. "IDENT LE INT_LIT EOF".
inline std::string kinds(const std::string& text) {
    auto r = lex(text);
    std::string s;
    for (const auto& t : r->tokens) {
        if (!s.empty()) s += ' ';
        s += bminor::tokenKindName(t.kind);
    }
    return s;
}

/// Prints an expression fully parenthesized: "a + b * c" -> "(a + (b * c))".
class Parenthesizer : public bminor::ast::Visitor {
public:
    std::string out;
    static std::string of(bminor::ast::Node* n) {
        Parenthesizer p;
        if (n) n->accept(p);
        return p.out;
    }

    void visit(bminor::ast::Identifier& n) override { out = n.name; }
    void visit(bminor::ast::IntLiteral& n) override { out = std::to_string(n.value); }
    void visit(bminor::ast::CharLiteral& n) override { out = n.spelling; }
    void visit(bminor::ast::StringLiteral& n) override { out = n.spelling; }
    void visit(bminor::ast::BoolLiteral& n) override { out = n.value ? "true" : "false"; }
    void visit(bminor::ast::BinaryExpr& n) override {
        out = "(" + of(n.left.get()) + " " + bminor::ast::binaryOpSpelling(n.op) + " " + of(n.right.get()) + ")";
    }
    void visit(bminor::ast::UnaryExpr& n) override {
        out = "(" + std::string(bminor::ast::unaryOpSpelling(n.op)) + of(n.operand.get()) + ")";
    }
    void visit(bminor::ast::PostfixExpr& n) override {
        out = "(" + of(n.operand.get()) + bminor::ast::postfixOpSpelling(n.op) + ")";
    }
    void visit(bminor::ast::AssignExpr& n) override {
        out = "(" + of(n.target.get()) + " = " + of(n.value.get()) + ")";
    }
    void visit(bminor::ast::IndexExpr& n) override { out = of(n.array.get()) + "[" + of(n.index.get()) + "]"; }
    void visit(bminor::ast::CallExpr& n) override {
        out = of(n.callee.get()) + "(";
        for (std::size_t i = 0; i < n.args.size(); ++i) out += (i ? ", " : "") + of(n.args[i].get());
        out += ")";
    }
    void visit(bminor::ast::InitList& n) override {
        out = "{";
        for (std::size_t i = 0; i < n.elements.size(); ++i) out += (i ? ", " : "") + of(n.elements[i].get());
        out += "}";
    }
    // Not expressions:
    void visit(bminor::ast::Program&) override {}
    void visit(bminor::ast::VarDecl&) override {}
    void visit(bminor::ast::FuncDecl&) override {}
    void visit(bminor::ast::Param&) override {}
    void visit(bminor::ast::TypeSpec&) override {}
    void visit(bminor::ast::Block&) override {}
    void visit(bminor::ast::DeclStmt&) override {}
    void visit(bminor::ast::ExprStmt&) override {}
    void visit(bminor::ast::IfStmt&) override {}
    void visit(bminor::ast::ForStmt&) override {}
    void visit(bminor::ast::PrintStmt&) override {}
    void visit(bminor::ast::ReturnStmt&) override {}
};

/// Parses "x: integer = <expr>;" and returns the initializer, parenthesized.
inline std::string expr(const std::string& e) {
    auto r = parse("x: integer = " + e + ";");
    if (r->errors() || !r->program || r->program->decls.empty()) return "<error: " + r->diag(0) + ">";
    auto* v = static_cast<bminor::ast::VarDecl*>(r->program->decls[0].get());
    return Parenthesizer::of(v->init.get());
}

}  // namespace testhelp
