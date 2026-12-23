#pragma once
#include "semantic/resolver.hpp"
namespace bminor {
class TypeChecker : public ast::RecursiveVisitor {
 DiagnosticEngine& diag; TypePtr result;
 void error(ast::Node& n,const std::string& msg);
 TypePtr check(ast::Node* n);
 bool compatible(TypePtr a,TypePtr b);
 bool require(ast::Node& n,TypePtr t,SemanticKind k);
 bool lvalue(ast::Expr* e);
 void initializer(ast::Expr* e,TypePtr expected);
public:
 explicit TypeChecker(DiagnosticEngine& d):diag(d){}
#define TC(N) void visit(ast::N&) override;
 TC(VarDecl) TC(FuncDecl) TC(Param) TC(TypeSpec) TC(IntLiteral) TC(CharLiteral) TC(StringLiteral) TC(BoolLiteral) TC(BinaryExpr) TC(UnaryExpr) TC(PostfixExpr) TC(AssignExpr) TC(IndexExpr) TC(CallExpr) TC(IfStmt) TC(ForStmt) TC(ReturnStmt) TC(PrintStmt)
#undef TC
};
}
