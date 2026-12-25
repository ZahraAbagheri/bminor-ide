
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

TEST(completion_ignores_line_comments) {
    SymbolTable table;
    addVariable(table.global(), "apple");
    const auto context = completionContext("return app // app", table.global());
    CHECK(context.inComment);
    CHECK(complete(table.global(), context, 16).empty());
}

TEST(completion_ignores_block_comments) {
    SymbolTable table;
    addVariable(table.global(), "apple");
    const auto context = completionContext("return app /* app", table.global());
    CHECK(context.inComment);
    CHECK(complete(table.global(), context, 17).empty());
}

TEST(completion_ignores_unterminated_strings) {
    SymbolTable table;
    addVariable(table.global(), "apple");
    const auto context = completionContext("print \"app", table.global());
    CHECK(context.inString);
    CHECK(complete(table.global(), context, 10).empty());
}

TEST(completion_handles_escaped_quotes) {
    SymbolTable table;
    addVariable(table.global(), "apple");
    const auto context = completionContext("print \"a\\\"b\" + app", table.global());
    CHECK(!context.inString);
    CHECK(!context.inComment);
    CHECK_EQ(context.prefix, std::string("app"));
}

TEST(completion_resumes_after_line_comment) {
    SymbolTable table;
    addVariable(table.global(), "apple");
    const auto context = completionContext("// comment\napp", table.global());
    CHECK(!context.inComment);
    CHECK_EQ(context.prefix, std::string("app"));
}

TEST(completion_suggests_function_type_only_after_declaration_colon) {
    SymbolTable table;
    const auto declaration = completionContext("callback: ", table.global());
    CHECK(declaration.typePosition);
    CHECK(declaration.functionTypeAllowed);
    const auto returnType = completionContext("callback: function ", table.global());
    CHECK(returnType.typePosition);
    CHECK(!returnType.functionTypeAllowed);
    const auto declarationItems = complete(table.global(), declaration, 10);
    const auto returnItems = complete(table.global(), returnType, 20);
    CHECK(contains(declarationItems, "function"));
    CHECK(!contains(returnItems, "function"));
}

TEST(completion_suggests_array_element_types) {
    SymbolTable table;
    const auto context = completionContext("values: array[] ", table.global());
    CHECK(context.typePosition);
    const auto items = complete(table.global(), context, 16);
    CHECK(contains(items, "integer"));
    CHECK(contains(items, "string"));
}

TEST(completion_uses_function_parameter_type_at_call_site) {
    SymbolTable table;
    addVariable(table.global(), "number", SemanticKind::Integer);
    addVariable(table.global(), "flag", SemanticKind::Boolean);

    Symbol function;
    function.name = "consume";
    function.kind = SymbolKind::Function;
    function.signature = SemanticType::function(
        SemanticType::primitive(SemanticKind::Void),
        {SemanticType::primitive(SemanticKind::Integer)});
    function.type = function.signature;
    table.global().insert(std::move(function));

    const auto context = completionContext("consume(", table.global());
    CHECK(context.expected != nullptr);
    const auto items = complete(table.global(), context, 100);
    CHECK(!items.empty());
    if (!items.empty()) CHECK_EQ(items.front().name, std::string("number"));
}
