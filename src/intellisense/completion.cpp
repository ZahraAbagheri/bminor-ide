#include "intellisense/completion.hpp"

#include <cctype>
#include <unordered_set>

namespace bminor {
namespace {

bool ident(char c) {
    const auto ch = static_cast<unsigned char>(c);
    return std::isalnum(ch) || c == '_';
}

void trim(std::string_view& text) {
    while (!text.empty() &&
           std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
}

enum class LexicalState { Code, LineComment, BlockComment, String, Character };

LexicalState stateAt(std::string_view text) {
    LexicalState state = LexicalState::Code;
    bool escaped = false;

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        const char next = i + 1 < text.size() ? text[i + 1] : '\0';

        switch (state) {
        case LexicalState::Code:
            if (ch == '/' && next == '/') {
                state = LexicalState::LineComment;
                ++i;
            } else if (ch == '/' && next == '*') {
                state = LexicalState::BlockComment;
                ++i;
            } else if (ch == '"') {
                state = LexicalState::String;
                escaped = false;
            } else if (ch == '\'') {
                state = LexicalState::Character;
                escaped = false;
            }
            break;
        case LexicalState::LineComment:
            if (ch == '\n') state = LexicalState::Code;
            break;
        case LexicalState::BlockComment:
            if (ch == '*' && next == '/') {
                state = LexicalState::Code;
                ++i;
            }
            break;
        case LexicalState::String:
        case LexicalState::Character: {
            const char terminator = state == LexicalState::String ? '"' : '\'';
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == terminator) {
                state = LexicalState::Code;
            }
            break;
        }
        }
    }
    return state;
}

} // namespace

CompletionContext completionContext(std::string_view text, const Scope& scope) {
    CompletionContext context;
    const auto lexicalState = stateAt(text);
    context.inComment = lexicalState == LexicalState::LineComment ||
                        lexicalState == LexicalState::BlockComment;
    context.inString = lexicalState == LexicalState::String ||
                       lexicalState == LexicalState::Character;

    if (context.inComment || context.inString) return context;

    std::size_t prefixStart = text.size();
    while (prefixStart && ident(text[prefixStart - 1])) --prefixStart;
    context.prefix = std::string(text.substr(prefixStart));

    auto beforePrefix = text.substr(0, prefixStart);
    trim(beforePrefix);

    context.typePosition = !beforePrefix.empty() && beforePrefix.back() == ':';
    if (context.typePosition) {
        context.functionTypeAllowed = true;
    } else {
        std::size_t wordStart = beforePrefix.size();
        while (wordStart && ident(beforePrefix[wordStart - 1])) --wordStart;
        const auto word = beforePrefix.substr(wordStart);
        context.typePosition = word == "function";
    }

    // A type may follow the closing bracket of an array type, e.g.
    // "values: array[] " or "values: array[10] ".
    if (!context.typePosition && !beforePrefix.empty() &&
        beforePrefix.back() == ']') {
        std::size_t arrayStart = beforePrefix.rfind("array");
        if (arrayStart != std::string_view::npos &&
            beforePrefix.substr(arrayStart).find('[') != std::string_view::npos) {
            context.typePosition = true;
        }
    }

    // Find the innermost call whose argument list contains the cursor.
    int depth = 0;
    std::size_t argument = 0;
    for (std::size_t i = beforePrefix.size(); i > 0;) {
        const char ch = beforePrefix[--i];
        if (ch == ')') {
            ++depth;
        } else if (ch == '(') {
            if (depth) {
                --depth;
                continue;
            }

            auto calleeText = beforePrefix.substr(0, i);
            trim(calleeText);
            std::size_t nameStart = calleeText.size();
            while (nameStart && ident(calleeText[nameStart - 1])) --nameStart;
            const auto calleeName = std::string(calleeText.substr(nameStart));
            const Symbol* callee = scope.lookup(calleeName);
            if (callee && callee->signature &&
                callee->signature->kind == SemanticKind::Function &&
                argument < callee->signature->parameters.size()) {
Â Â Â Â Â Â Â Â Â Â Â Â Â Â Â  context.expected = callee->signature->parameters[argument];
Â Â Â Â Â Â Â Â Â Â Â  }
Â Â Â Â Â Â Â Â Â Â Â  break;
Â Â Â Â Â Â Â  } else if (ch == ',' && depth == 0) {
Â Â Â Â Â Â Â Â Â Â Â  ++argument;
Â Â Â Â Â Â Â  }
Â Â Â  }

Â Â Â  return context;
}

std::vector<CompletionItem> complete(const Scope& scope,
                                     const CompletionContext& context,
                                     uint32_t offset) {
    std::vector<CompletionItem> out;
    if (context.inComment || context.inString) return out;

    const auto matches = [&](const std::string& name) {
        return name.compare(0, context.prefix.size(), context.prefix) == 0;
    };

    if (context.typePosition) {
        for (const char* name : {"integer", "boolean", "char", "string",
                                 "void", "array"}) {
            if (matches(name)) out.push_back({name, "type", name, 0});
        }
        if (context.functionTypeAllowed && matches("function")) {
            out.push_back({"function", "type", "function", 0});
        }
    } else {
        std::unordered_set<std::string> seen;
        int distance = 0;
        for (auto current = &scope; current; current = current->parent, ++distance) {
            for (const auto& entry : current->symbols) {
                const auto& symbol = *entry.second;
                if (current->parent &&
                    symbol.kind != SymbolKind::Parameter &&
                    symbol.definition_loc.offset > offset) {
                    continue;
                }
                if (!seen.insert(symbol.name).second || !matches(symbol.name)) continue;

                auto valueType = symbol.type;
                if (symbol.kind == SymbolKind::Function && symbol.signature) {
                    valueType = symbol.signature->result;
                }
                const int typeBonus =
                    context.expected && sameType(context.expected, valueType) ? 100 : 0;
                const int score = 100 - distance * 5 + typeBonus;
                out.push_back({symbol.name,
                               symbol.kind == SymbolKind::Function ? "function" :
                               symbol.kind == SymbolKind::Parameter ? "parameter" : "variable",
                               symbol.type ? symbol.type->str() : "",
                               score});
            }
        }
    }

    std::sort(out.begin(), out.end(), [](const auto& left, const auto& right) {
        return left.score != right.score ? left.score > right.score
                                         : left.name < right.name;
    });
    return out;
}

} // namespace bminor
