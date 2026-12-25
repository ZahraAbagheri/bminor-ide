#pragma once
#include "semantic/symbol_table.hpp"
#include <string_view>
namespace bminor {
struct CompletionItem { std::string name, kind, type; int score; };
struct CompletionContext {
    std::string prefix;
    TypePtr expected;
    bool typePosition = false;
    bool inComment = false;
    bool inString = false;
    bool functionTypeAllowed = false;
};
CompletionContext completionContext(std::string_view text, const Scope& scope);
std::vector<CompletionItem> complete(const Scope& scope, const CompletionContext& context, uint32_t offset);
}
