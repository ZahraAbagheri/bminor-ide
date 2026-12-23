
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

TEST(resolver_forward_reference) {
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

    CHECK_EQ(r->errors(), std::size_t(0));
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
