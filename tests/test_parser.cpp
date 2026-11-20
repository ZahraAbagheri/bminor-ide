// Unit tests for the parser: precedence and associativity, declarations,
// statements, AST locations and panic-mode error recovery.
#include "ast/ast_printer.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

#include <sstream>

using namespace bminor;
using namespace bminor::ast;
using testhelp::expr;
using testhelp::parse;

namespace {
FuncDecl* func(testhelp::Result& r, std::size_t i) {
    if (!r.program || i >= r.program->decls.size()) return nullptr;
    Decl* d = r.program->decls[i].get();
    return d->kind == NodeKind::FuncDecl ? static_cast<FuncDecl*>(d) : nullptr;
}
std::string tree(Node& n) {
    std::ostringstream os;
    printTree(os, n);
    return os.str();
}
}  // namespace

// ---- precedence and associativity --------------------------------------------

TEST(parser_arithmetic_precedence) {
    CHECK_EQ(expr("a + b * c"), std::string("(a + (b * c))"));
    CHECK_EQ(expr("a * b + c"), std::string("((a * b) + c)"));
    CHECK_EQ(expr("(a + b) * c"), std::string("((a + b) * c)"));
    CHECK_EQ(expr("a + b % c - d / e"), std::string("((a + (b % c)) - (d / e))"));
}

TEST(parser_left_associativity) {
    CHECK_EQ(expr("a - b - c"), std::string("((a - b) - c)"));
    CHECK_EQ(expr("a / b / c"), std::string("((a / b) / c)"));
    CHECK_EQ(expr("a || b || c"), std::string("((a || b) || c)"));
}

TEST(parser_exponent_is_right_associative_and_above_multiplication) {
    CHECK_EQ(expr("2 ^ 3 ^ 2"), std::string("(2 ^ (3 ^ 2))"));
    CHECK_EQ(expr("a * b ^ c"), std::string("(a * (b ^ c))"));
}

TEST(parser_unary_binds_tighter_than_exponent) {
    // Thain's table lists unary - and ! above ^.
    CHECK_EQ(expr("-x ^ 2"), std::string("((-x) ^ 2)"));
    CHECK_EQ(expr("2 ^ -1"), std::string("(2 ^ (-1))"));
    CHECK_EQ(expr("!!a"), std::string("(!(!a))"));
    CHECK_EQ(expr("- -a"), std::string("(-(-a))"));
}

TEST(parser_comparison_and_logic) {
    CHECK_EQ(expr("a < b && c >= d || e"), std::string("(((a < b) && (c >= d)) || e)"));
    CHECK_EQ(expr("a || b && c"), std::string("(a || (b && c))"));
    CHECK_EQ(expr("a + 1 == b * 2"), std::string("((a + 1) == (b * 2))"));
    CHECK_EQ(expr("!a && b"), std::string("((!a) && b)"));
}

TEST(parser_postfix_operators) {
    CHECK_EQ(expr("a[i]"), std::string("a[i]"));
    CHECK_EQ(expr("a[i][j]"), std::string("a[i][j]"));
    CHECK_EQ(expr("f(x, y + 1)"), std::string("f(x, (y + 1))"));
    CHECK_EQ(expr("f()"), std::string("f()"));
    CHECK_EQ(expr("i++ + 1"), std::string("((i++) + 1)"));
    CHECK_EQ(expr("-a[i]++"), std::string("(-(a[i]++))"));
}

TEST(parser_assignment_is_right_associative) {
    CHECK_EQ(expr("a = b = c + 1"), std::string("(a = (b = (c + 1)))"));
    CHECK_EQ(expr("a[i] = 0"), std::string("(a[i] = 0)"));
}

TEST(parser_literals) {
    CHECK_EQ(expr("'q'"), std::string("'q'"));
    CHECK_EQ(expr("\"hi\\n\""), std::string("\"hi\\n\""));
    CHECK_EQ(expr("true || false"), std::string("(true || false)"));
}

// ---- declarations --------------------------------------------------------------

TEST(parser_global_declarations) {
    auto r = parse(
        "x: integer;\n"
        "y: integer = 123;\n"
        "b: boolean = false;\n"
        "c: char = 'q';\n"
        "s: string = \"hello bminor\\n\";\n"
        "a: array [5] integer = {1, 2, 3, 4, 5};\n"
        "m: array [2] array [3] integer;\n");
    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK_EQ(r->program->decls.size(), std::size_t(7));
    auto* a = static_cast<VarDecl*>(r->program->decls[5].get());
    CHECK_EQ(a->declType->toString(), std::string("array [5] integer"));
    CHECK_EQ(testhelp::Parenthesizer::of(a->init.get()), std::string("{1, 2, 3, 4, 5}"));
    CHECK(a->isGlobal);
    auto* m = static_cast<VarDecl*>(r->program->decls[6].get());
    CHECK_EQ(m->declType->toString(), std::string("array [2] array [3] integer"));
}

TEST(parser_function_definition_and_prototype) {
    auto r = parse(
        "printf: function void ( s: string );\n"
        "square: function integer ( x: integer ) = { return x^2; }\n"
        "sum: function integer ( a: array [] integer, n: integer ) = { return 0; }\n"
        "main: function integer () = { return 0; }\n");
    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK(func(*r, 0) && func(*r, 0)->isPrototype());
    CHECK(func(*r, 1) && !func(*r, 1)->isPrototype());
    CHECK_EQ(func(*r, 1)->params.size(), std::size_t(1));
    CHECK_EQ(func(*r, 2)->params[0]->declType->toString(), std::string("array [] integer"));
    CHECK_EQ(func(*r, 3)->params.size(), std::size_t(0));
    CHECK_EQ(func(*r, 3)->returnType->toString(), std::string("integer"));
}

// ---- statements ------------------------------------------------------------------

TEST(parser_statements) {
    auto r = parse(
        "main: function integer () = {\n"
        "  i: integer;\n"
        "  for (i = 0; i < 10; i++) print i, \"\\n\";\n"
        "  for (;;) { }\n"
        "  if (i > 3) return 1; else { return 2; }\n"
        "  { inner: integer = 1; }\n"
        "  print;\n"
        "  return;\n"
        "}\n");
    CHECK_EQ(r->errors(), std::size_t(0));
    Block* body = func(*r, 0)->body.get();
    CHECK_EQ(body->stmts.size(), std::size_t(7));
    CHECK(body->stmts[0]->kind == NodeKind::DeclStmt);
    auto* f1 = static_cast<ForStmt*>(body->stmts[1].get());
    CHECK(f1->init && f1->cond && f1->step);
    auto* f2 = static_cast<ForStmt*>(body->stmts[2].get());
    CHECK(!f2->init && !f2->cond && !f2->step);
    auto* ifs = static_cast<IfStmt*>(body->stmts[3].get());
    CHECK(ifs->elseStmt && ifs->elseStmt->kind == NodeKind::Block);
    CHECK(body->stmts[4]->kind == NodeKind::Block);
    CHECK_EQ(static_cast<PrintStmt*>(body->stmts[5].get())->args.size(), std::size_t(0));
    CHECK(!static_cast<ReturnStmt*>(body->stmts[6].get())->value);
}

TEST(parser_dangling_else_binds_to_nearest_if) {
    auto r = parse("f: function void () = { if (a) if (b) x = 1; else x = 2; }");
    CHECK_EQ(r->errors(), std::size_t(0));
    auto* outer = static_cast<IfStmt*>(func(*r, 0)->body->stmts[0].get());
    CHECK(outer->elseStmt == nullptr);
    auto* inner = static_cast<IfStmt*>(outer->thenStmt.get());
    CHECK(inner->kind == NodeKind::IfStmt);
    CHECK(inner->elseStmt != nullptr);
}

TEST(parser_ast_dump_matches_spec_example) {
    // The example from the project description: return n * factorial(n - 1);
    auto r = parse("f: function integer (n: integer) = {\n"
                   "\n"
                   "    return n * factorial(n - 1);\n"
                   "}\n");
    CHECK_EQ(r->errors(), std::size_t(0));
    Stmt* ret = func(*r, 0)->body->stmts[0].get();
    CHECK_EQ(tree(*ret), std::string("ReturnStmt(loc=3:5)\n"
                                     "  value: BinaryExpr(op='*', loc=3:12)\n"
                                     "    left: Identifier(name='n', loc=3:12)\n"
                                     "    right: CallExpr(callee='factorial', loc=3:16)\n"
                                     "      args[0]: BinaryExpr(op='-', loc=3:26)\n"
                                     "        left: Identifier(name='n', loc=3:26)\n"
                                     "        right: IntLiteral(value=1, loc=3:30)\n"));
}

TEST(parser_type_annotation_slot_is_empty) {
    auto r = parse("x: integer = 1 + 2;");
    auto* v = static_cast<VarDecl*>(r->program->decls[0].get());
    CHECK(v->type == nullptr);
    CHECK(v->init->type == nullptr);
}

TEST(parser_dot_output) {
    auto r = parse("x: integer = 1;");
    std::ostringstream os;
    printDot(os, *r->program);
    CHECK(os.str().find("digraph AST") != std::string::npos);
    CHECK(os.str().find("VarDecl(name='x'") != std::string::npos);
}

// ---- error handling and recovery ---------------------------------------------------

TEST(parser_missing_semicolon_at_end_of_line_is_repaired) {
    auto r = parse("main: function integer () = {\n  x: integer = 1\n  print x;\n  return 0;\n}\n");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK_EQ(r->diag(0), std::string("2:17 expected ';' after the declaration of 'x', found 'print'"));
    CHECK_EQ(func(*r, 0)->body->stmts.size(), std::size_t(3));  // nothing was lost
}

TEST(parser_missing_paren_before_brace_is_repaired) {
    auto r = parse("f: function void () = { if (x > 0 { print x; } }");
    CHECK_EQ(r->errors(), std::size_t(1));
    auto* ifs = static_cast<IfStmt*>(func(*r, 0)->body->stmts[0].get());
    CHECK(ifs->kind == NodeKind::IfStmt && ifs->thenStmt->kind == NodeKind::Block);
}

TEST(parser_panic_mode_skips_to_semicolon) {
    auto r = parse("f: function void () = {\n  x = 3 + * 4;\n  y = 2;\n}\n");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK_EQ(r->diag(0), std::string("2:11 expected an expression, found '*'"));
    // The broken statement is dropped; the next one is parsed.
    CHECK_EQ(func(*r, 0)->body->stmts.size(), std::size_t(1));
}

TEST(parser_reports_independent_errors_once_each) {
    auto r = parse(
        "a: integer = ;\n"                         // 1
        "b integer;\n"                             // 2
        "f: function integer (x integer) = {\n"    // 3 (function kept)
        "  y: integer = (1 + 2;\n"                 // 4 (repaired)
        "  else y = 3;\n"                          // 5
        "  return y\n"                             // 6 (repaired)
        "}\n"
        "print 5;\n"                               // 7
        "g: function void () = { }\n");
    CHECK_EQ(r->errors(), std::size_t(7));
    // The two broken globals are dropped; f (with its bad parameter) and g survive.
    CHECK_EQ(r->program->decls.size(), std::size_t(2));
    CHECK(func(*r, 0) && func(*r, 0)->name == "f");
    CHECK(func(*r, 1) && func(*r, 1)->name == "g");
}

TEST(parser_initializer_braces_do_not_end_the_block) {
    auto r = parse("f: function void () = {\n  a: array [3] integer = {1 2, 3};\n  b: integer = 1;\n}\n");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK_EQ(func(*r, 0)->body->stmts.size(), std::size_t(1));  // b survives inside f
    CHECK_EQ(r->program->decls.size(), std::size_t(1));
}

TEST(parser_unclosed_block_at_eof) {
    auto r = parse("f: function void () = {\n  print 1;\n");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("expected '}' to close the block") != std::string::npos);
    CHECK_EQ(r->diags.all()[0].notes.size(), std::size_t(1));
    CHECK_EQ(func(*r, 0)->body->stmts.size(), std::size_t(1));
}

TEST(parser_stray_closing_brace) {
    auto r = parse("f: function void () = { }\n}\ng: function void () = { }\n");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK_EQ(r->program->decls.size(), std::size_t(2));
}

TEST(parser_statement_at_global_scope) {
    auto r = parse("print 1;\nx: integer;");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("only allowed inside a function body") != std::string::npos);
    CHECK_EQ(r->program->decls.size(), std::size_t(1));
}

TEST(parser_c_style_declaration_hint) {
    auto r = parse("f: function void () = { integer x = 1; }");
    CHECK(r->diag(0).find("write 'name: integer") != std::string::npos);
}

TEST(parser_while_is_reported_but_parsed) {
    auto r = parse("f: function void () = { while (x > 0) x--; }");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("no while loop") != std::string::npos);
    CHECK(func(*r, 0)->body->stmts[0]->kind == NodeKind::ForStmt);
}

TEST(parser_invalid_assignment_target) {
    auto r = parse("f: function void () = { 3 = x; f() = 1; a[1] = 2; }");
    CHECK_EQ(r->errors(), std::size_t(2));
}

TEST(parser_nested_function_definition) {
    auto r = parse("f: function void () = { g: function void () = { } }");
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("nested function") != std::string::npos);
}

TEST(parser_prefix_increment_hint) {
    auto r = parse("f: function void () = { ++x; }");
    CHECK(r->diag(0).find("postfix") != std::string::npos);
}

TEST(parser_lexical_error_does_not_cascade) {
    // The unterminated string swallows the ';' and the '@' is dropped: only
    // the two lexical errors are reported, no follow-up syntax errors.
    auto r = parse("s: string = \"abc;\nx: integer = 1 @ 2;\n");
    CHECK_EQ(r->errors(), std::size_t(2));
    CHECK(r->diags.all()[0].phase == Phase::Lexical);
    CHECK(r->diags.all()[1].phase == Phase::Lexical);
}

TEST(parser_deep_nesting_is_an_error_not_a_crash) {
    std::string deep = "x: integer = " + std::string(20000, '(') + "1" + std::string(20000, ')') + ";";
    auto r = parse(deep);
    CHECK_EQ(r->errors(), std::size_t(1));
    CHECK(r->diag(0).find("nested too deeply") != std::string::npos);
}

TEST(parser_empty_program) {
    auto r = parse("");
    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK_EQ(r->program->decls.size(), std::size_t(0));
}
