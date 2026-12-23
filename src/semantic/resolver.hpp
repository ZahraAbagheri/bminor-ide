#pragma once
#include "ast/ast.hpp"
#include "semantic/symbol_table.hpp"
#include "common/diagnostics.hpp"
#include <unordered_map>
namespace bminor {
class Resolver : public ast::RecursiveVisitor {
    DiagnosticEngine& diag;
    Scope* current;
    bool globalPass=false;
    void declare(ast::Decl& d, TypePtr t, SymbolKind k, bool defined);
public:
    SymbolTable table;
    std::unordered_map<const ast::Node*, Symbol*> bindings;
    std::unordered_map<const ast::Node*, Scope*> scopes;
    explicit Resolver(DiagnosticEngine& d):diag(d),current(nullptr){}
    static TypePtr convert(ast::TypeSpec* t);
    static TypePtr signature(ast::FuncDecl& f);
    void visit(ast::Program&) override;
    void visit(ast::VarDecl&) override;
    void visit(ast::FuncDecl&) override;
    void visit(ast::Param&) override;
    void visit(ast::Block&) override;
    void visit(ast::IfStmt&) override;
    void visit(ast::ForStmt&) override;
    void visit(ast::Identifier&) override;
	void visit(ast::AssignExpr&) override;
   
};
}
