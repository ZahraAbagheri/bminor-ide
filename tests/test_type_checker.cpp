
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "semantic/resolver.hpp"
#include "semantic/type_checker.hpp"

using namespace bminor;

namespace {

std::unique_ptr<testhelp::Result> analyze(const std::string& code) {
    auto r = testhelp::parse(code);

    Resolver resolver(r->diags);
    r->program->accept(resolver);

    TypeChecker checker(r->diags);
    r->program->accept(checker);

    return r;
}

bool hasError(const DiagnosticEngine& diags,
              const std::string& message) {
    for (const auto& d : diags.all()) {
        if (d.severity == Severity::Error &&
            d.message.find(message) != std::string::npos)
            return true;
    }
    return false;
}

}

TEST(type_checker_valid_arithmetic) {
    auto r = analyze(
        "main: function integer () = {"
        "  return 10 + 2 * 3;"
        "}"
    );

    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(type_checker_assignment_mismatch) {
    auto r = analyze(
        "main: function integer () = {"
        "  x: integer = 10;"
        "  x = true;"
        "  return x;"
        "}"
    );

    CHECK(hasError(r->diags, "assignment type mismatch"));
}

TEST(type_checker_invalid_arithmetic) {
    auto r = analyze(
        "main: function integer () = {"
        "  return 10 + true;"
        "}"
    );

    CHECK(hasError(r->diags, "invalid operands"));
}

TEST(type_checker_invalid_logical_operands) {
    auto r = analyze(
        "main: function boolean () = {"
        "  return true && 10;"
        "}"
    );

    CHECK(hasError(r->diags, "invalid operands"));
}

TEST(type_checker_return_mismatch) {
    auto r = analyze(
        "main: function integer () = {"
        "  return true;"
        "}"
    );

    CHECK(hasError(r->diags, "return type mismatch"));
}

TEST(type_checker_argument_type_mismatch) {
    auto r = analyze(
        "f: function integer (x: integer) = { return x; }"
        "main: function integer () = { return f(true); }"
    );

    CHECK(hasError(r->diags, "argument type mismatch"));
}

TEST(type_checker_argument_count_mismatch) {
    auto r = analyze(
        "f: function integer (x: integer) = { return x; }"
        "main: function integer () = { return f(1, 2); }"
    );

    CHECK(hasError(r->diags, "wrong number of arguments"));
}

TEST(type_checker_if_condition) {
    auto r = analyze(
        "main: function integer () = {"
        "  if (10) { return 1; }"
        "  return 0;"
        "}"
    );

    CHECK(hasError(r->diags, "expected boolean"));
}

TEST(type_checker_for_condition) {
    auto r = analyze(
        "main: function integer () = {"
        "  for (1; 10; 1) { return 1; }"
        "  return 0;"
        "}"
    );

    CHECK(hasError(r->diags, "expected boolean"));
}

TEST(type_checker_array_index_type) {
    auto r = analyze(
        "main: function integer () = {"
        "  a: array [3] integer = {1, 2, 3};"
        "  return a[true];"
        "}"
    );

    CHECK(hasError(r->diags, "expected integer"));
}

TEST(type_checker_array_bounds) {
    auto r = analyze(
        "main: function integer () = {"
        "  a: array [3] integer = {1, 2, 3};"
        "  return a[5];"
        "}"
    );

    CHECK(hasError(r->diags, "array index out of bounds"));
}

TEST(type_checker_array_initializer) {
    auto r = analyze(
        "main: function integer () = {"
        "  a: array [3] integer = {1, true, 3};"
        "  return 0;"
        "}"
    );

    CHECK(hasError(r->diags, "initializer type mismatch"));
}

TEST(type_checker_valid_function_call) {
    auto r = analyze(
        "sum: function integer (x: integer, y: integer) = {"
        "  return x + y;"
        "}"
        "main: function integer () = {"
        "  return sum(10, 20);"
        "}"
    );

    CHECK_EQ(r->errors(), std::size_t(0));
}

TEST(type_checker_ordered_comparison_rejects_char) {
    auto r = analyze(
        "main: function boolean () = {"
        "  a: char = 'a';"
        "  b: char = 'b';"
        "  return a < b;"
        "}"
    );
    CHECK(hasError(r->diags, "invalid operands"));
}

TEST(type_checker_ordered_comparison_accepts_integer) {
    auto r = analyze(
        "main: function boolean () = { return 1 < 2; }"
    );
    CHECK_EQ(r->errors(), std::size_t(0));
}
