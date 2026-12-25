#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "intellisense/hover.hpp"

using namespace bminor;

TEST(hover_finds_identifier_at_first_byte) {
    const std::string source =
        "value: integer = 1;\n"
        "main: function integer () = { return value; }";
    auto parsed = testhelp::parse(source);
    Resolver resolver(parsed->diags);
    parsed->program->accept(resolver);

    const auto offset = static_cast<uint32_t>(source.rfind("value"));
    const Symbol* symbol = symbolAt(resolver, offset);
    CHECK(symbol != nullptr);
    if (symbol) CHECK_EQ(symbol->name, std::string("value"));
}

TEST(hover_finds_identifier_at_last_byte) {
    const std::string source =
        "value: integer = 1;\n"
        "main: function integer () = { return value; }";
    auto parsed = testhelp::parse(source);
    Resolver resolver(parsed->diags);
    parsed->program->accept(resolver);

    const auto offset = static_cast<uint32_t>(source.rfind("value") + 4);
    CHECK(symbolAt(resolver, offset) != nullptr);
}

TEST(hover_uses_exclusive_identifier_end) {
    const std::string source =
        "value: integer = 1;\n"
        "main: function integer () = { return value; }";
    auto parsed = testhelp::parse(source);
    Resolver resolver(parsed->diags);
    parsed->program->accept(resolver);

    const auto offset = static_cast<uint32_t>(source.rfind("value") + 5);
    CHECK(symbolAt(resolver, offset) == nullptr);
}

TEST(hover_returns_null_for_non_identifier_offsets) {
    const std::string source =
        "value: integer = 1;\n"
        "main: function integer () = { return value; }";
    auto parsed = testhelp::parse(source);
    Resolver resolver(parsed->diags);
    parsed->program->accept(resolver);

    const auto offset = static_cast<uint32_t>(source.rfind("return") + 6);
    CHECK(symbolAt(resolver, offset) == nullptr);
}
