#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>
namespace bminor {
struct SemanticType;
using TypePtr = std::shared_ptr<const SemanticType>;
enum class SemanticKind { Integer, Boolean, Char, String, Void, Array, Function, Error };
struct SemanticType {
    SemanticKind kind;
    TypePtr element;
    std::optional<std::int64_t> size;
    TypePtr result;
    std::vector<TypePtr> parameters;
    explicit SemanticType(SemanticKind k): kind(k) {}
    static TypePtr primitive(SemanticKind k) { return std::make_shared<SemanticType>(k); }
    static TypePtr array(TypePtr e, std::optional<std::int64_t> n = {}) {
        auto t = std::make_shared<SemanticType>(SemanticKind::Array); t->element=e; t->size=n; return t;
    }
    static TypePtr function(TypePtr r, std::vector<TypePtr> p) {
        auto t=std::make_shared<SemanticType>(SemanticKind::Function); t->result=r; t->parameters=std::move(p); return t;
    }
    std::string str() const {
        switch(kind) {
        case SemanticKind::Integer:return "integer";
        case SemanticKind::Boolean:return "boolean";
        case SemanticKind::Char:return "char";
        case SemanticKind::String:return "string";
        case SemanticKind::Void:return "void";
        case SemanticKind::Error:return "<error>";
        case SemanticKind::Array:return "array ["+(size?std::to_string(*size):"")+"] "+element->str();
        case SemanticKind::Function:{std::string s="function "+result->str()+" ("; for(std::size_t i=0;i<parameters.size();++i){if(i)s+=", ";s+=parameters[i]->str();}return s+")";}
        } return "<error>";
    }
};
inline bool sameType(const TypePtr& a,const TypePtr& b) {
    if(!a||!b||a->kind!=b->kind)return false;
    if(a->kind==SemanticKind::Array)return a->size==b->size&&sameType(a->element,b->element);
    if(a->kind==SemanticKind::Function){if(!sameType(a->result,b->result)||a->parameters.size()!=b->parameters.size())return false;for(std::size_t i=0;i<a->parameters.size();++i)if(!sameType(a->parameters[i],b->parameters[i]))return false;}
    return true;
}
}
