#include "ast/ast_printer.hpp"

#include <ostream>

#include "lexer/token.hpp"  // escapeForDisplay

namespace bminor::ast {

namespace {

std::string quote(const std::string& s) { return "'" + escapeForDisplay(s) + "'"; }

/// Builds a TreeView for one node (and, recursively, its children).
class Describer : public Visitor {
public:
    TreeView result;

    static TreeView of(Node* n) {
        Describer d;
        if (!n) return TreeView{"<null>", {}};
        n->accept(d);
        return std::move(d.result);
    }

private:
    // label helper: Name(attr1, attr2, loc=L:C)
    static std::string label(const Node& n, const std::string& attrs) {
        std::string s = nodeKindName(n.kind);
        s += '(';
        if (!attrs.empty()) s += attrs + ", ";
        s += "loc=" + n.loc.shortStr() + ')';
        return s;
    }
    void child(const std::string& edge, Node* n) {
        if (n) result.children.emplace_back(edge, of(n));
    }
    template <typename Vec>
    void children(const std::string& edge, Vec& v) {
        for (std::size_t i = 0; i < v.size(); ++i) child(edge + "[" + std::to_string(i) + "]", v[i].get());
    }

public:
    void visit(Program& n) override {
        result.label = "Program";
        children("decls", n.decls);
    }
    void visit(VarDecl& n) override {
        result.label = label(n, "name=" + quote(n.name) + (n.isGlobal ? ", global" : ""));
        child("type", n.declType.get());
        child("init", n.init.get());
    }
    void visit(FuncDecl& n) override {
        result.label = label(n, "name=" + quote(n.name) + (n.isPrototype() ? ", prototype" : ""));
        child("returnType", n.returnType.get());
        children("params", n.params);
        child("body", n.body.get());
    }
    void visit(Param& n) override {
        result.label = label(n, "name=" + quote(n.name));
        child("type", n.declType.get());
    }
    void visit(TypeSpec& n) override {
        result.label = label(n, typeKindName(n.typeKind));
        child("size", n.arraySize.get());
        child("element", n.element.get());
    }
    void visit(Block& n) override {
        result.label = label(n, "");
        children("stmts", n.stmts);
    }
    void visit(DeclStmt& n) override {
        // A DeclStmt only wraps its declaration; show the declaration directly.
        result = of(n.decl.get());
    }
    void visit(ExprStmt& n) override {
        result.label = label(n, "");
        child("expr", n.expr.get());
    }
    void visit(IfStmt& n) override {
        result.label = label(n, "");
        child("cond", n.cond.get());
        child("then", n.thenStmt.get());
        child("else", n.elseStmt.get());
    }
    void visit(ForStmt& n) override {
        result.label = label(n, "");
        child("init", n.init.get());
        child("cond", n.cond.get());
        child("step", n.step.get());
        child("body", n.body.get());
    }
    void visit(PrintStmt& n) override {
        result.label = label(n, "");
        children("args", n.args);
    }
    void visit(ReturnStmt& n) override {
        result.label = label(n, "");
        child("value", n.value.get());
    }
    void visit(Identifier& n) override { result.label = label(n, "name=" + quote(n.name)); }
    void visit(IntLiteral& n) override { result.label = label(n, "value=" + std::to_string(n.value)); }
    void visit(CharLiteral& n) override { result.label = label(n, "value=" + escapeForDisplay(n.spelling)); }
    void visit(StringLiteral& n) override { result.label = label(n, "value=" + escapeForDisplay(n.spelling)); }
    void visit(BoolLiteral& n) override { result.label = label(n, n.value ? "value=true" : "value=false"); }
    void visit(BinaryExpr& n) override {
        result.label = label(n, "op=" + quote(binaryOpSpelling(n.op)));
        child("left", n.left.get());
        child("right", n.right.get());
    }
    void visit(UnaryExpr& n) override {
        result.label = label(n, "op=" + quote(unaryOpSpelling(n.op)));
        child("operand", n.operand.get());
    }
    void visit(PostfixExpr& n) override {
        result.label = label(n, "op=" + quote(postfixOpSpelling(n.op)));
        child("operand", n.operand.get());
    }
    void visit(AssignExpr& n) override {
        result.label = label(n, "");
        child("target", n.target.get());
        child("value", n.value.get());
    }
    void visit(IndexExpr& n) override {
        result.label = label(n, "");
        child("array", n.array.get());
        child("index", n.index.get());
    }
    void visit(CallExpr& n) override {
        std::string name = n.calleeName();
        if (!name.empty()) {
            result.label = label(n, "callee=" + quote(name));
        } else {
            result.label = label(n, "");
            child("callee", n.callee.get());
        }
        children("args", n.args);
    }
    void visit(InitList& n) override {
        result.label = label(n, std::to_string(n.elements.size()) + " element(s)");
        children("elements", n.elements);
    }
};

void printText(std::ostream& os, const TreeView& t, const std::string& indent) {
    for (const auto& [edge, sub] : t.children) {
        os << indent << edge << ": " << sub.label << '\n';
        printText(os, sub, indent + "  ");
    }
}

std::string dotEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

int emitDot(std::ostream& os, const TreeView& t, int& counter) {
    int id = counter++;
    os << "  n" << id << " [label=\"" << dotEscape(t.label) << "\"];\n";
    for (const auto& [edge, sub] : t.children) {
        int childId = emitDot(os, sub, counter);
        os << "  n" << id << " -> n" << childId << " [label=\"" << dotEscape(edge) << "\"];\n";
    }
    return id;
}

}  // namespace

TreeView describe(Node& root) { return Describer::of(&root); }

void printTree(std::ostream& os, Node& root) {
    TreeView t = describe(root);
    os << t.label << '\n';
    printText(os, t, "  ");
}

void printDot(std::ostream& os, Node& root) {
    TreeView t = describe(root);
    os << "digraph AST {\n"
          "  node [shape=box, fontname=\"monospace\", fontsize=10];\n"
          "  edge [fontname=\"monospace\", fontsize=9];\n";
    int counter = 0;
    emitDot(os, t, counter);
    os << "}\n";
}

}  // namespace bminor::ast
