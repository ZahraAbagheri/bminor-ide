#include "semantic/resolver.hpp"
namespace bminor {
using namespace ast;
TypePtr Resolver::convert(TypeSpec* t){
    if(!t)return SemanticType::primitive(SemanticKind::Error);
    switch(t->typeKind){
    case TypeKind::Integer:return SemanticType::primitive(SemanticKind::Integer);
    case TypeKind::Boolean:return SemanticType::primitive(SemanticKind::Boolean);
    case TypeKind::Char:return SemanticType::primitive(SemanticKind::Char);
    case TypeKind::String:return SemanticType::primitive(SemanticKind::String);
    case TypeKind::Void:return SemanticType::primitive(SemanticKind::Void);
    case TypeKind::Array:{std::optional<std::int64_t> n;if(auto p=dynamic_cast<IntLiteral*>(t->arraySize.get()))n=p->value;return SemanticType::array(convert(t->element.get()),n);}
    }return SemanticType::primitive(SemanticKind::Error);
}
TypePtr Resolver::signature(FuncDecl& f){std::vector<TypePtr> p;for(auto& x:f.params)p.push_back(convert(x->declType.get()));return SemanticType::function(convert(f.returnType.get()),p);}
void Resolver::declare(Decl& d,TypePtr t,SymbolKind k,bool defined){
    d.type=t;
    if(auto old=current->local(d.name)){
        if(k==SymbolKind::Function&&old->kind==k&&sameType(t,old->type)&&!(defined&&old->defined)){old->defined|=defined;bindings[&d]=old;return;}
        diag.error(Phase::Semantic,d.loc,d.name.size(),"duplicate or conflicting declaration: "+d.name);return;
    }
    if(current->parent&&current->parent->lookup(d.name))diag.warning(Phase::Semantic,d.loc,d.name.size(),"declaration shadows: "+d.name);
    Symbol s;s.name=d.name;s.type=t;s.kind=k;s.definition_loc=d.loc;s.defined=defined;s.is_initialized=k==SymbolKind::Function;if(k==SymbolKind::Function)s.signature=t;bindings[&d]=current->insert(std::move(s));
}
void Resolver::visit(Program& p){current=&table.global();scopes[&p]=current;globalPass=true;for(auto& d:p.decls)if(d)d->accept(*this);globalPass=false;for(auto& d:p.decls)if(d)d->accept(*this);}
void Resolver::visit(VarDecl& d){if(globalPass){declare(d,convert(d.declType.get()),SymbolKind::Variable,true);return;}if(!d.isGlobal)declare(d,convert(d.declType.get()),SymbolKind::Variable,true);RecursiveVisitor::visit(d);auto it=bindings.find(&d);if(it!=bindings.end())it->second->is_initialized=bool(d.init);}
void Resolver::visit(FuncDecl& f){if(globalPass){declare(f,signature(f),SymbolKind::Function,!f.isPrototype());return;}if(!f.isGlobal)declare(f,signature(f),SymbolKind::Function,!f.isPrototype());if(!f.body)return;auto saved=current;current=current->child();scopes[&f]=current;for(auto& p:f.params)p->accept(*this);scopes[f.body.get()]=current;for(auto& s:f.body->stmts)if(s)s->accept(*this);current=saved;}
void Resolver::visit(Param& p){p.type=convert(p.declType.get());if(current->local(p.name)){diag.error(Phase::Semantic,p.loc,p.name.size(),"duplicate parameter: "+p.name);return;}if(current->parent&&current->parent->lookup(p.name))diag.warning(Phase::Semantic,p.loc,p.name.size(),"parameter shadows: "+p.name);Symbol s;s.name=p.name;s.kind=SymbolKind::Parameter;s.type=p.type;s.definition_loc=p.loc;s.is_initialized=true;bindings[&p]=current->insert(std::move(s));}
void Resolver::visit(Block& b){auto saved=current;current=current->child();scopes[&b]=current;RecursiveVisitor::visit(b);current=saved;}
void Resolver::visit(Identifier& i){auto s=current->lookup(i.name);if(!s){diag.error(Phase::Semantic,i.loc,i.name.size(),"undefined identifier: "+i.name);i.type=SemanticType::primitive(SemanticKind::Error);return;}bindings[&i]=s;i.type=s->type;s->references.push_back(i.loc);s->is_used=true;}
}
