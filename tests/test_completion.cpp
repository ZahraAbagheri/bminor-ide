
#include "test_framework.hpp"
#include "intellisense/completion.hpp"

using namespace bminor;

namespace {

void addVariable(Scope& scope, const std::string& name,
                 SemanticKind kind = SemanticKind::Integer) {
    Symbol s;
    s.name = name;
    s.kind = SymbolKind::Variable;
    s.type = SemanticType::primitive(kind);
    s.is_initialized = true;
    scope.insert(std::move(s));
}

bool contains(const std::vector<CompletionItem>& items,
              const std::string& name) {
    for (const auto& item : items) {
        if (item.name == name)
            return true;
    }
    return false;
}

}

TEST(completion_visible_symbols) {
    SymbolTable table;

    addVariable(table.global(), "apple");
    addVariable(table.global(), "banana");

    CompletionContext context;
    auto items = complete(table.global(), context, 100);

    CHECK(contains(items, "apple"));
    CHECK(contains(items, "banana"));
}

TEST(completion_prefix_filter) {
    SymbolTable table;

    addVariable(table.global(), "apple");
    addVariable(table.global(), "banana");

    CompletionContext context;
    context.prefix = "app";

    auto items = complete(table.global(), context, 100);

    CHECK(contains(items, "apple"));
    CHECK(!contains(items, "banana"));
}

TEST(completion_parent_scope) {
    SymbolTable table;

    addVariable(table.global(), "outer");

    auto* child = table.global().child();
    addVariable(*child, "inner");

    CompletionContext context;
    auto items = complete(*child, context, 100);

    CHECK(contains(items, "outer"));
    CHECK(contains(items, "inner"));
}

TEST(completion_hidden_scope) {
    SymbolTable table;

    addVariable(table.global(), "outer");

    auto* child = table.global().child();
    addVariable(*child, "inner");

    CompletionContext context;
    auto items = complete(table.global(), context, 100);

    CHECK(contains(items, "outer"));
    CHECK(!contains(items, "inner"));
}

TEST(completion_expected_type_ranking) {
    SymbolTable table;

    addVariable(table.global(), "number",
                SemanticKind::Integer);
    addVariable(table.global(), "flag",
                SemanticKind::Boolean);

    CompletionContext context;
    context.expected =
        SemanticType::primitive(SemanticKind::Integer);

    auto items = complete(table.global(), context, 100);

    CHECK(!items.empty());

    if (!items.empty()) {
        CHECK_EQ(items.front().name, std::string("number"));
    }
}

TEST(completion_type_suggestions) {
    SymbolTable table;

    CompletionContext context;
    context.typePosition = true;

    auto items = complete(table.global(), context, 100);

    CHECK(contains(items, "integer"));
    CHECK(contains(items, "boolean"));
    CHECK(contains(items, "char"));
    CHECK(contains(items, "string"));
    CHECK(contains(items, "array"));
}

TEST(completion_context_prefix) {
    SymbolTable table;

    auto context = completionContext(
        "return app", table.global());

    CHECK_EQ(context.prefix, std::string("app"));
}
