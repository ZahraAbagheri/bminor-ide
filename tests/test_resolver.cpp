
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "semantic/resolver.hpp"

using namespace bminor;

namespace {

bool hasDiagnostic(const DiagnosticEngine& diags,
                   const std::string& message) {
    for (const auto& d : diags.all()) {
        if (d.message.find(message) != std::string::npos)
            return true;
    }
    return false;
}

}

TEST(resolver_duplicate_declaration) {
    auto r = testhelp::parse(
        "x: integer = 1;"
        "x: integer = 2;"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags,
        "duplicate or conflicting declaration"));
}

TEST(resolver_undefined_identifier) {
    auto r = testhelp::parse(
        "main: function integer () = { return x; }"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags,
        "undefined identifier: x"));
}

TEST(resolver_scope_isolation) {
    auto r = testhelp::parse(
        "main: function integer () = {"
        "  { x: integer = 1; }"
        "  return x;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags,
        "undefined identifier: x"));
}

TEST(resolver_shadowing_warning) {
    auto r = testhelp::parse(
        "x: integer = 1;"
        "main: function integer () = {"
        "  x: integer = 2;"
        "  return x;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK_EQ(r->errors(), std::size_t(0));
    CHECK(hasDiagnostic(r->diags,
        "declaration shadows: x"));
}

TEST(resolver_forward_reference_requires_prototype) {
    auto r = testhelp::parse(
        "main: function integer () = {"
        "  return sum(5);"
        "}"
        "sum: function integer (x: integer) = {"
        "  return x + 1;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags, "function used before declaration: sum"));
}

TEST(resolver_global_variable_forward_reference) {
    auto r = testhelp::parse(
        "main: function integer () = { return later; }"
        "later: integer = 7;"
    );
    Resolver resolver(r->diags);
    r->program->accept(resolver);
    CHECK(hasDiagnostic(r->diags, "global variable used before declaration: later"));
}

TEST(resolver_function_prototype) {
    auto r = testhelp::parse(
        "sum: function integer (x: integer);"
        "main: function integer () = {"
        "  return sum(5);"
        "}"
        "sum: function integer (x: integer) = {"
        "  return x + 1;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(resolver_conflicting_prototype) {
    auto r = testhelp::parse(
        "sum: function integer (x: integer);"
        "sum: function boolean (x: integer) = {"
        "  return true;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags,
        "duplicate or conflicting declaration"));
}

TEST(resolver_duplicate_parameter) {
    auto r = testhelp::parse(
        "f: function integer (x: integer, x: integer) = {"
        "  return x;"
        "}"
    );

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    CHECK(hasDiagnostic(r->diags,
        "duplicate parameter: x"));
}

TEST(resolver_definite_initialization_merges_if_branches) {
    auto r = testhelp::parse(
        "main: function integer () = {"
        "  x: integer;"
        "  if (true) { x = 1; } else { x = 2; }"
        "  return x;"
        "}"
    );
    Resolver resolver(r->diags);
    r->program->accept(resolver);
    CHECK(!hasDiagnostic(r->diags, "variable may be uninitialized: x"));
}

TEST(resolver_if_without_else_is_not_definitely_initialized) {
    auto r = testhelp::parse(
        "main: function integer () = {"
        "  x: integer;"
        "  if (true) { x = 1; }"
        "  return x;"
        "}"
    );
    Resolver resolver(r->diags);
    r->program->accept(resolver);
    CHECK(hasDiagnostic(r->diags, "variable may be uninitialized: x"));
}

TEST(resolver_loop_body_does_not_guarantee_initialization) {
    auto r = testhelp::parse(
        "main: function integer () = {"
        "  x: integer;"
        "  for (; true; ) { x = 1; }"
        "  return x;"
        "}"
    );
    Resolver resolver(r->diags);
    r->program->accept(resolver);
    CHECK(hasDiagnostic(r->diags, "variable may be uninitialized: x"));
}
