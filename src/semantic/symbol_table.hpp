#pragma once
#include "semantic/semantic_type.hpp"
#include "common/source.hpp"
#include <unordered_map>
#include <utility>
#include <algorithm>
namespace bminor {
enum class SymbolKind { Variable, Function, Parameter };
struct Scope;
struct Symbol {
    std::string name;
    SymbolKind kind = SymbolKind::Variable;
    TypePtr type;
    Scope* scope = nullptr;
    SourceLoc definition_loc{};
    std::vector<SourceLoc> references;
    TypePtr signature;
    bool is_initialized = false;
    bool is_used = false;
    bool defined = false;
};
struct Scope {
    Scope* parent = nullptr;
    std::vector<std::unique_ptr<Scope>> children;
    std::unordered_map<std::string,std::unique_ptr<Symbol>> symbols;
    Symbol* local(const std::string& name) const {
        auto it=symbols.find(name); return it==symbols.end()?nullptr:it->second.get();
    }
    Symbol* lookup(const std::string& name) const {
        for(auto s=this;s;s=s->parent)if(auto p=s->local(name))return p;
        return nullptr;
    }
    Symbol* insert(Symbol symbol) {
        if(local(symbol.name))return nullptr;
        symbol.scope=this; auto name=symbol.name;
        auto p=std::make_unique<Symbol>(std::move(symbol)); auto raw=p.get();
        symbols.emplace(std::move(name),std::move(p)); return raw;
    }
    Scope* child() {
        auto p=std::make_unique<Scope>();p->parent=this;auto raw=p.get();children.push_back(std::move(p));return raw;
    }
    std::vector<Symbol*> visible() const {
        std::unordered_map<std::string,Symbol*> seen;
        for(auto s=this;s;s=s->parent)for(auto& entry:s->symbols)seen.emplace(entry.first,entry.second.get());
        std::vector<Symbol*> out;for(auto& entry:seen)out.push_back(entry.second);
        std::sort(out.begin(),out.end(),[](auto a,auto b){return a->name<b->name;});return out;
    }
};
class SymbolTable {
    Scope root_;
public:
    Scope& global(){return root_;}
    const Scope& global() const{return root_;}
};
}
