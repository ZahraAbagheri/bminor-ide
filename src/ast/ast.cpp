#include "ast/ast.hpp"

namespace bminor::ast {

const char* nodeKindName(NodeKind k) {
    switch (k) {
#define BMINOR_X(name) \
    case NodeKind::name: return #name;
        BMINOR_AST_NODES(BMINOR_X)
#undef BMINOR_X
    }
    return "?";
}

const char* typeKindName(TypeKind k) {
    switch (k) {
        case TypeKind::Integer: return "integer";
        case TypeKind::Boolean: return "boolean";
        case TypeKind::Char: return "char";
        case TypeKind::String: return "string";
        case TypeKind::Void: return "void";
        case TypeKind::Array: return "array";
    }
    return "?";
}

std::string TypeSpec::toString() const {
    if (typeKind != TypeKind::Array) return typeKindName(typeKind);
    std::string s = "array [";
    if (arraySize && arraySize->kind == NodeKind::IntLiteral) {
        s += std::to_string(static_cast<const IntLiteral&>(*arraySize).value);
    } else if (arraySize) {
        s += "...";
    }
    s += "] ";
    s += element ? element->toString() : std::string("?");
    return s;
}

const char* binaryOpSpelling(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return "+";
        case BinaryOp::Sub: return "-";
        case BinaryOp::Mul: return "*";
        case BinaryOp::Div: return "/";
        case BinaryOp::Mod: return "%";
        case BinaryOp::Pow: return "^";
        case BinaryOp::Lt: return "<";
        case BinaryOp::Le: return "<=";
        case BinaryOp::Gt: return ">";
        case BinaryOp::Ge: return ">=";
        case BinaryOp::Eq: return "==";
        case BinaryOp::Ne: return "!=";
        case BinaryOp::And: return "&&";
        case BinaryOp::Or: return "||";
    }
    return "?";
}

const char* unaryOpSpelling(UnaryOp op) { return op == UnaryOp::Neg ? "-" : "!"; }
const char* postfixOpSpelling(PostfixOp op) { return op == PostfixOp::Inc ? "++" : "--"; }

std::string CallExpr::calleeName() const {
    if (callee && callee->kind == NodeKind::Identifier) return static_cast<const Identifier&>(*callee).name;
    return "";
}

// ---------------------------------------------------------------------------
// RecursiveVisitor: default traversal in source order.
// ---------------------------------------------------------------------------
void RecursiveVisitor::visit(Program& n) {
    for (auto& d : n.decls) walk(d.get());
}
void RecursiveVisitor::visit(VarDecl& n) {
    walk(n.declType.get());
    walk(n.init.get());
}
void RecursiveVisitor::visit(FuncDecl& n) {
    walk(n.returnType.get());
    for (auto& p : n.params) walk(p.get());
    walk(n.body.get());
}
void RecursiveVisitor::visit(Param& n) { walk(n.declType.get()); }
void RecursiveVisitor::visit(TypeSpec& n) {
    walk(n.arraySize.get());
    walk(n.element.get());
}
void RecursiveVisitor::visit(Block& n) {
    for (auto& s : n.stmts) walk(s.get());
}
void RecursiveVisitor::visit(DeclStmt& n) { walk(n.decl.get()); }
void RecursiveVisitor::visit(ExprStmt& n) { walk(n.expr.get()); }
void RecursiveVisitor::visit(IfStmt& n) {
    walk(n.cond.get());
    walk(n.thenStmt.get());
    walk(n.elseStmt.get());
}
void RecursiveVisitor::visit(ForStmt& n) {
    walk(n.init.get());
    walk(n.cond.get());
    walk(n.step.get());
    walk(n.body.get());
}
void RecursiveVisitor::visit(PrintStmt& n) {
    for (auto& a : n.args) walk(a.get());
}
void RecursiveVisitor::visit(ReturnStmt& n) { walk(n.value.get()); }
void RecursiveVisitor::visit(Identifier&) {}
void RecursiveVisitor::visit(IntLiteral&) {}
void RecursiveVisitor::visit(CharLiteral&) {}
void RecursiveVisitor::visit(StringLiteral&) {}
void RecursiveVisitor::visit(BoolLiteral&) {}
void RecursiveVisitor::visit(BinaryExpr& n) {
    walk(n.left.get());
    walk(n.right.get());
}
void RecursiveVisitor::visit(UnaryExpr& n) { walk(n.operand.get()); }
void RecursiveVisitor::visit(PostfixExpr& n) { walk(n.operand.get()); }
void RecursiveVisitor::visit(AssignExpr& n) {
    walk(n.target.get());
    walk(n.value.get());
}
void RecursiveVisitor::visit(IndexExpr& n) {
    walk(n.array.get());
    walk(n.index.get());
}
void RecursiveVisitor::visit(CallExpr& n) {
    walk(n.callee.get());
    for (auto& a : n.args) walk(a.get());
}
void RecursiveVisitor::visit(InitList& n) {
    for (auto& e : n.elements) walk(e.get());
}

}  // namespace bminor::ast
