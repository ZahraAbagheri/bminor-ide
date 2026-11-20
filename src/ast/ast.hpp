// ast.hpp - abstract syntax tree for B-Minor.
//
// Design notes
//  * Leaves are literals and identifiers; internal nodes are declarations,
//    statements and operators.
//  * Every node stores the SourceLoc of its first token (`loc`).
//  * Every node has a `type` slot. The parser leaves it null; the semantic
//    analyzer (phase 2) fills it in. SemanticType is only forward-declared
//    here so phase 1 does not depend on the type system.
//  * Children are owned with std::unique_ptr; a null child means "absent"
//    (e.g. the else branch of an if, or the body of a function prototype).
//  * Traversal uses the classic Visitor pattern: each node's accept() calls
//    the matching visit() overload (double dispatch).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/source.hpp"

namespace bminor {
struct SemanticType;  // defined by the semantic analyzer (phase 2)
}

namespace bminor::ast {

#define BMINOR_AST_NODES(X) \
    X(Program)              \
    X(VarDecl)              \
    X(FuncDecl)             \
    X(Param)                \
    X(TypeSpec)             \
    X(Block)                \
    X(DeclStmt)             \
    X(ExprStmt)             \
    X(IfStmt)               \
    X(ForStmt)              \
    X(PrintStmt)            \
    X(ReturnStmt)           \
    X(Identifier)           \
    X(IntLiteral)           \
    X(CharLiteral)          \
    X(StringLiteral)        \
    X(BoolLiteral)          \
    X(BinaryExpr)           \
    X(UnaryExpr)            \
    X(PostfixExpr)          \
    X(AssignExpr)           \
    X(IndexExpr)            \
    X(CallExpr)             \
    X(InitList)

enum class NodeKind : uint8_t {
#define BMINOR_X(name) name,
    BMINOR_AST_NODES(BMINOR_X)
#undef BMINOR_X
};

const char* nodeKindName(NodeKind k);

// Forward declarations of all node classes.
#define BMINOR_X(name) struct name;
BMINOR_AST_NODES(BMINOR_X)
#undef BMINOR_X

/// Visitor interface: one visit() per concrete node class.
class Visitor {
public:
    virtual ~Visitor() = default;
#define BMINOR_X(name) virtual void visit(name& node) = 0;
    BMINOR_AST_NODES(BMINOR_X)
#undef BMINOR_X
};

/// Base of every AST node.
struct Node {
    NodeKind kind;
    SourceLoc loc;                               ///< location of the node's first token
    std::shared_ptr<const SemanticType> type;    ///< null until semantic analysis

    Node(NodeKind k, SourceLoc l) : kind(k), loc(l) {}
    virtual ~Node() = default;
    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;

    virtual void accept(Visitor& v) = 0;
};

#define BMINOR_ACCEPT \
    void accept(Visitor& v) override { v.visit(*this); }

struct Expr : Node {
    using Node::Node;
};
struct Stmt : Node {
    using Node::Node;
};

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// ---------------------------------------------------------------------------
// Types as written in the source:  integer | boolean | char | string | void
//                                  | array [ size? ] element-type
// ---------------------------------------------------------------------------
enum class TypeKind : uint8_t { Integer, Boolean, Char, String, Void, Array };
const char* typeKindName(TypeKind k);

struct TypeSpec : Node {
    TypeKind typeKind;
    ExprPtr arraySize;                   ///< Array only; null for "array []"
    std::unique_ptr<TypeSpec> element;   ///< Array only
    TypeSpec(SourceLoc l, TypeKind k) : Node(NodeKind::TypeSpec, l), typeKind(k) {}
    /// Source-like spelling, e.g. "array [] integer".
    std::string toString() const;
    BMINOR_ACCEPT
};

// ---------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------
struct Decl : Node {
    std::string name;
    SourceLoc nameLoc;  ///< same as loc: a declaration starts with its name
    Decl(NodeKind k, SourceLoc l, std::string n) : Node(k, l), name(std::move(n)), nameLoc(l) {}
};

/// name : type [= initializer] ;
struct VarDecl : Decl {
    std::unique_ptr<TypeSpec> declType;
    ExprPtr init;  ///< null when absent; an InitList for "{...}"
    bool isGlobal = false;
    VarDecl(SourceLoc l, std::string n) : Decl(NodeKind::VarDecl, l, std::move(n)) {}
    BMINOR_ACCEPT
};

/// name : type   (inside a function's parameter list)
struct Param : Node {
    std::string name;
    std::unique_ptr<TypeSpec> declType;
    Param(SourceLoc l, std::string n) : Node(NodeKind::Param, l), name(std::move(n)) {}
    BMINOR_ACCEPT
};

/// name : function return-type ( params ) = { body }     (definition)
/// name : function return-type ( params ) ;              (prototype, body == null)
struct FuncDecl : Decl {
    std::unique_ptr<TypeSpec> returnType;
    std::vector<std::unique_ptr<Param>> params;
    std::unique_ptr<Block> body;
    bool isGlobal = true;
    FuncDecl(SourceLoc l, std::string n) : Decl(NodeKind::FuncDecl, l, std::move(n)) {}
    bool isPrototype() const { return body == nullptr; }
    BMINOR_ACCEPT
};

struct Program : Node {
    std::vector<std::unique_ptr<Decl>> decls;
    explicit Program(SourceLoc l) : Node(NodeKind::Program, l) {}
    BMINOR_ACCEPT
};

// ---------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------
struct Block : Stmt {
    std::vector<StmtPtr> stmts;
    SourceLoc endLoc;  ///< location of the closing '}' (invalid if missing)
    explicit Block(SourceLoc l) : Stmt(NodeKind::Block, l) {}
    BMINOR_ACCEPT
};

/// A local declaration used as a statement.
struct DeclStmt : Stmt {
    std::unique_ptr<Decl> decl;
    DeclStmt(SourceLoc l, std::unique_ptr<Decl> d) : Stmt(NodeKind::DeclStmt, l), decl(std::move(d)) {}
    BMINOR_ACCEPT
};

struct ExprStmt : Stmt {
    ExprPtr expr;
    ExprStmt(SourceLoc l, ExprPtr e) : Stmt(NodeKind::ExprStmt, l), expr(std::move(e)) {}
    BMINOR_ACCEPT
};

struct IfStmt : Stmt {
    ExprPtr cond;
    StmtPtr thenStmt;
    StmtPtr elseStmt;  ///< null when there is no else branch
    explicit IfStmt(SourceLoc l) : Stmt(NodeKind::IfStmt, l) {}
    BMINOR_ACCEPT
};

/// for ( init? ; cond? ; step? ) body
struct ForStmt : Stmt {
    ExprPtr init, cond, step;  ///< each may be null
    StmtPtr body;
    explicit ForStmt(SourceLoc l) : Stmt(NodeKind::ForStmt, l) {}
    BMINOR_ACCEPT
};

/// print expr, expr, ... ;
struct PrintStmt : Stmt {
    std::vector<ExprPtr> args;
    explicit PrintStmt(SourceLoc l) : Stmt(NodeKind::PrintStmt, l) {}
    BMINOR_ACCEPT
};

struct ReturnStmt : Stmt {
    ExprPtr value;  ///< null for "return;"
    explicit ReturnStmt(SourceLoc l) : Stmt(NodeKind::ReturnStmt, l) {}
    BMINOR_ACCEPT
};

// ---------------------------------------------------------------------------
// Expressions: leaves
// ---------------------------------------------------------------------------
struct Identifier : Expr {
    std::string name;
    Identifier(SourceLoc l, std::string n) : Expr(NodeKind::Identifier, l), name(std::move(n)) {}
    BMINOR_ACCEPT
};

struct IntLiteral : Expr {
    int64_t value;
    IntLiteral(SourceLoc l, int64_t v) : Expr(NodeKind::IntLiteral, l), value(v) {}
    BMINOR_ACCEPT
};

struct CharLiteral : Expr {
    char value;
    std::string spelling;  ///< as written, e.g. '\n'
    CharLiteral(SourceLoc l, char v, std::string s)
        : Expr(NodeKind::CharLiteral, l), value(v), spelling(std::move(s)) {}
    BMINOR_ACCEPT
};

struct StringLiteral : Expr {
    std::string value;     ///< after escape processing
    std::string spelling;  ///< as written, including the quotes
    StringLiteral(SourceLoc l, std::string v, std::string s)
        : Expr(NodeKind::StringLiteral, l), value(std::move(v)), spelling(std::move(s)) {}
    BMINOR_ACCEPT
};

struct BoolLiteral : Expr {
    bool value;
    BoolLiteral(SourceLoc l, bool v) : Expr(NodeKind::BoolLiteral, l), value(v) {}
    BMINOR_ACCEPT
};

// ---------------------------------------------------------------------------
// Expressions: operators
// ---------------------------------------------------------------------------
enum class BinaryOp : uint8_t { Add, Sub, Mul, Div, Mod, Pow, Lt, Le, Gt, Ge, Eq, Ne, And, Or };
enum class UnaryOp : uint8_t { Neg, Not };
enum class PostfixOp : uint8_t { Inc, Dec };

const char* binaryOpSpelling(BinaryOp op);
const char* unaryOpSpelling(UnaryOp op);
const char* postfixOpSpelling(PostfixOp op);

struct BinaryExpr : Expr {
    BinaryOp op;
    SourceLoc opLoc;
    ExprPtr left, right;
    BinaryExpr(SourceLoc l, BinaryOp o, SourceLoc ol, ExprPtr lhs, ExprPtr rhs)
        : Expr(NodeKind::BinaryExpr, l), op(o), opLoc(ol), left(std::move(lhs)), right(std::move(rhs)) {}
    BMINOR_ACCEPT
};

/// -x   !x
struct UnaryExpr : Expr {
    UnaryOp op;
    ExprPtr operand;
    UnaryExpr(SourceLoc l, UnaryOp o, ExprPtr e) : Expr(NodeKind::UnaryExpr, l), op(o), operand(std::move(e)) {}
    BMINOR_ACCEPT
};

/// x++   x--
struct PostfixExpr : Expr {
    PostfixOp op;
    ExprPtr operand;
    PostfixExpr(SourceLoc l, PostfixOp o, ExprPtr e)
        : Expr(NodeKind::PostfixExpr, l), op(o), operand(std::move(e)) {}
    BMINOR_ACCEPT
};

/// target = value   (right associative; target must be a variable or element)
struct AssignExpr : Expr {
    ExprPtr target, value;
    SourceLoc opLoc;
    AssignExpr(SourceLoc l, ExprPtr t, SourceLoc ol, ExprPtr v)
        : Expr(NodeKind::AssignExpr, l), target(std::move(t)), value(std::move(v)), opLoc(ol) {}
    BMINOR_ACCEPT
};

/// array [ index ]
struct IndexExpr : Expr {
    ExprPtr array, index;
    IndexExpr(SourceLoc l, ExprPtr a, ExprPtr i)
        : Expr(NodeKind::IndexExpr, l), array(std::move(a)), index(std::move(i)) {}
    BMINOR_ACCEPT
};

/// callee ( args )
struct CallExpr : Expr {
    ExprPtr callee;  ///< an Identifier in every valid B-Minor program
    std::vector<ExprPtr> args;
    CallExpr(SourceLoc l, ExprPtr c) : Expr(NodeKind::CallExpr, l), callee(std::move(c)) {}
    /// Name of the called function, or "" if the callee is not an identifier.
    std::string calleeName() const;
    BMINOR_ACCEPT
};

/// { e1, e2, ... }   (only valid as a variable initializer)
struct InitList : Expr {
    std::vector<ExprPtr> elements;
    explicit InitList(SourceLoc l) : Expr(NodeKind::InitList, l) {}
    BMINOR_ACCEPT
};

#undef BMINOR_ACCEPT

/// A visitor that walks the whole tree in source order. Override the visit()
/// methods you care about and call RecursiveVisitor::visit(node) to continue
/// into the children.
class RecursiveVisitor : public Visitor {
public:
#define BMINOR_X(name) void visit(name& node) override;
    BMINOR_AST_NODES(BMINOR_X)
#undef BMINOR_X
protected:
    void walk(Node* n) {
        if (n) n->accept(*this);
    }
};

}  // namespace bminor::ast
