
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "semantic/resolver.hpp"
#include "semantic/type_checker.hpp"

using namespace bminor;

namespace {

std::unique_ptr<testhelp::Result> analyzeDiagnostics(
    const std::string& code) {

    auto r = testhelp::parse(code);

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    TypeChecker checker(r->diags);
    r->program->accept(checker);

    return r;
}

bool containsDiagnostic(const DiagnosticEngine& diags,
                        Severity severity,
                        const std::string& message) {
    for (const auto& d : diags.all()) {
        if (d.severity == severity &&
            d.message.find(message) != std::string::npos)
            return true;
    }
    return false;
}

}

TEST(diagnostics_unused_variable) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {"
        "  x: integer = 10;"
        "  return 0;"
        "}"
    );

    CHECK(containsDiagnostic(r->diags,
        Severity::Info, "unused variable: x"));
}

TEST(diagnostics_uninitialized_variable) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {"
        "  x: integer;"
        "  return x;"
        "}"
    );

    CHECK(containsDiagnostic(r->diags,
        Severity::Warning, "variable may be uninitialized: x"));
}

TEST(diagnostics_initialized_after_assignment) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {"
        "  x: integer;"
        "  x = 10;"
        "  return x;"
        "}"
    );

    CHECK_EQ(r->errors(), std::size_t(0));

    CHECK(!containsDiagnostic(r->diags,
        Severity::Warning, "variable may be uninitialized"));
}

TEST(diagnostics_shadowing_severity) {
    auto r = analyzeDiagnostics(
        "x: integer = 1;"
        "main: function integer () = {"
        "  x: integer = 2;"
        "  return x;"
        "}"
    );

    CHECK(containsDiagnostic(r->diags,
        Severity::Warning, "declaration shadows: x"));

    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(diagnostics_multiple_semantic_errors) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {"
        "  x: integer = true;"
        "  y: boolean = 10;"
        "  z = 5;"
        "  return false;"
        "}"
    );

    CHECK(r->errors() >= 4);

    CHECK(containsDiagnostic(r->diags,
        Severity::Error, "undefined identifier: z"));

    CHECK(containsDiagnostic(r->diags,
        Severity::Error, "return type mismatch"));
}

TEST(diagnostics_semantic_phase_and_location) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {\n"
        "  return missing;\n"
        "}\n"
    );

    bool found = false;

    for (const auto& d : r->diags.all()) {
        if (d.message.find("undefined identifier: missing")
            != std::string::npos) {

            found = true;

            CHECK(d.phase == Phase::Semantic);
            CHECK(d.severity == Severity::Error);
            CHECK(d.length > 0);
            CHECK(d.loc.shortStr() == "2:10");
        }
    }

    CHECK(found);
}

TEST(diagnostics_valid_program) {
    auto r = analyzeDiagnostics(
        "main: function integer () = {"
        "  x: integer = 10;"
        "  return x;"
        "}"
    );

    CHECK_EQ(r->diags.all().size(), std::size_t(0));
}
