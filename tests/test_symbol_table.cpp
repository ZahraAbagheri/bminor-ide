
#include "test_framework.hpp"
#include "semantic/symbol_table.hpp"

using namespace bminor;

TEST(symbol_table_global_lookup) {
    SymbolTable table;

    Symbol s;
    s.name = "counter";
    s.kind = SymbolKind::Variable;
    s.type = SemanticType::primitive(SemanticKind::Integer);

    auto* inserted = table.global().insert(std::move(s));

    CHECK(inserted != nullptr);
    CHECK(table.global().lookup("counter") == inserted);
    CHECK(table.global().lookup("missing") == nullptr);
}

TEST(symbol_table_parent_lookup) {
    SymbolTable table;

    Symbol s;
    s.name = "globalVar";

    auto* global = table.global().insert(std::move(s));
    auto* child = table.global().child();

    CHECK(child->parent == &table.global());
    CHECK(child->lookup("globalVar") == global);
    CHECK(child->local("globalVar") == nullptr);
}

TEST(symbol_table_nested_scope) {
    SymbolTable table;

    auto* outer = table.global().child();
    auto* inner = outer->child();

    Symbol s;
    s.name = "localVar";

    auto* local = outer->insert(std::move(s));

    CHECK(inner->lookup("localVar") == local);
    CHECK(table.global().lookup("localVar") == nullptr);
}

TEST(symbol_table_shadowing) {
    SymbolTable table;

    Symbol first;
    first.name = "x";

    auto* global = table.global().insert(std::move(first));
    auto* child = table.global().child();

    Symbol second;
    second.name = "x";

    auto* local = child->insert(std::move(second));

    CHECK(global != local);
    CHECK(child->lookup("x") == local);
    CHECK(table.global().lookup("x") == global);
}

TEST(symbol_table_sibling_isolation) {
    SymbolTable table;

    auto* first = table.global().child();
    auto* second = table.global().child();

    Symbol s;
    s.name = "privateVar";

    first->insert(std::move(s));

    CHECK(first->lookup("privateVar") != nullptr);
    CHECK(second->lookup("privateVar") == nullptr);
}
