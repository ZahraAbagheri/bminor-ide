#include "intellisense/hover.hpp"

#include "ast/ast.hpp"

namespace bminor {

const Symbol* symbolAt(const Resolver& resolver, uint32_t offset) {
    for (const auto& entry : resolver.bindings) {
        const auto* identifier = dynamic_cast<const ast::Identifier*>(entry.first);
        const Symbol* symbol = entry.second;
        if (!identifier || !symbol) continue;

        const uint32_t begin = identifier->loc.offset;
        const uint32_t end = begin + static_cast<uint32_t>(identifier->name.size());
        if (offset >= begin && offset < end) return symbol;
    }
    return nullptr;
}

} // namespace bminor
