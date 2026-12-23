#include "intellisense/completion.hpp"
#include <cctype>
#include <unordered_set>
namespace bminor {
namespace {
bool ident(char c){return std::isalnum(static_cast<unsigned char>(c))||c=='_';}
void trim(std::string_view& s){while(!s.empty()&&std::isspace(static_cast<unsigned char>(s.back())))s.remove_suffix(1);}
}
CompletionContext completionContext(std::string_view text,const Scope& scope){
 CompletionContext c; size_t p=text.size(); while(p&&ident(text[p-1]))--p; c.prefix=std::string(text.substr(p)); text=text.substr(0,p); trim(text);
 c.typePosition=!text.empty()&&text.back()==':';
 if(!c.typePosition){size_t end=text.size(),start=end;while(start&&ident(text[start-1]))--start;auto word=text.substr(start,end-start);c.typePosition=word=="function";}
 int depth=0; size_t arg=0; for(size_t i=text.size();i>0;){char ch=text[--i];if(ch==')')++depth;else if(ch=='('){if(depth){--depth;continue;}auto before=text.substr(0,i);trim(before);size_t j=before.size();while(j&&ident(before[j-1]))--j;auto s=scope.lookup(std::string(before.substr(j)));if(s&&s->signature&&arg<s->signature->parameters.size())c.expected=s->signature->parameters[arg];break;}else if(ch==','&&!depth)++arg;}
 return c;
}
std::vector<CompletionItem> complete(const Scope& scope,const CompletionContext& c,uint32_t offset){
 std::vector<CompletionItem> out;auto matches=[&](const std::string& n){return n.compare(0,c.prefix.size(),c.prefix)==0;};
 if(c.typePosition){for(auto n:{"integer","boolean","char","string","array","function","void"})if(matches(n))out.push_back({n,"type",n,0});}
 else {std::unordered_set<std::string> seen;int distance=0;for(auto s=&scope;s;s=s->parent,++distance)for(auto& entry:s->symbols){auto& x=*entry.second;if(s->parent&&x.kind!=SymbolKind::Parameter&&x.definition_loc.offset>offset)continue;if(!seen.insert(x.name).second||!matches(x.name))continue;auto t=x.type;auto value=t;if(x.kind==SymbolKind::Function&&t)value=t->result;int score=100-distance*5+(c.expected&&sameType(c.expected,value)?100:0);out.push_back({x.name,x.kind==SymbolKind::Function?"function":x.kind==SymbolKind::Parameter?"parameter":"variable",t?t->str():"",score});}}
 std::sort(out.begin(),out.end(),[](const auto& a,const auto& b){return a.score!=b.score?a.score>b.score:a.name<b.name;});return out;
}
}
