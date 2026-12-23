#include "common.hpp"
#include <cctype>
namespace ch {
const Json& Json::at(const S& k)const{auto it=members.find(k);if(kind!=object||it==members.end())fail("Missing JSON field: "+k);return it->second;}
S Json::str()const{if(kind!=string)fail("Expected JSON string");return value;}
namespace {
struct Parser{
 const S& s;size_t i=0;
 void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\r'||s[i]=='\n'))++i;}
 bool take(char c){ws();if(i<s.size()&&s[i]==c){++i;return true;}return false;}
 void need(char c){if(!take(c))fail("Malformed JSON at byte "+std::to_string(i));}
 unsigned hex4(){unsigned n=0;for(int j=0;j<4;++j){if(i==s.size())fail("Invalid JSON escape");char c=s[i++];n*=16;if(c>='0'&&c<='9')n+=c-'0';else if(c>='a'&&c<='f')n+=c-'a'+10;else if(c>='A'&&c<='F')n+=c-'A'+10;else fail("Invalid JSON escape");}return n;}
 void utf(S& out,unsigned c){if(c<128)out+=char(c);else if(c<2048){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}else if(c<65536){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}else{out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}}
 S str(){need('"');S out;while(i<s.size()){unsigned char c=s[i++];if(c=='"')return out;if(c<32)fail("Invalid JSON control");if(c!='\\'){out+=char(c);continue;}if(i==s.size())fail("Invalid JSON escape");switch(s[i++]){case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;case 'u':{unsigned c=hex4();if(c>=0xd800&&c<=0xdbff){if(s.substr(i,2)!="\\u")fail("Missing JSON surrogate");i+=2;auto d=hex4();if(d<0xdc00||d>0xdfff)fail("Invalid JSON surrogate");c=0x10000+((c-0xd800)<<10)+(d-0xdc00);}else if(c>=0xdc00&&c<=0xdfff)fail("Invalid JSON surrogate");utf(out,c);break;}default:fail("Invalid JSON escape");}}fail("Unterminated JSON string");}
 Json parse(unsigned depth){if(depth>64)fail("JSON too deeply nested");ws();if(i==s.size())fail("Incomplete JSON");Json x;
 if(s[i]=='"'){x.kind=Json::string;x.value=str();return x;}
 if(take('{')){x.kind=Json::object;if(take('}'))return x;do{S key=str();need(':');auto val=parse(depth+1);if(!x.members.emplace(key,std::move(val)).second)fail("Duplicate JSON key");}while(take(','));need('}');return x;}
 if(take('[')){x.kind=Json::array;if(take(']'))return x;do{x.items.push_back(parse(depth+1));}while(take(','));need(']');return x;}
 for(auto lit:{"true","false","null"})if(s.compare(i,std::char_traits<char>::length(lit),lit)==0){x.kind=S(lit)=="null"?Json::nil:Json::boolean;x.value=lit;i+=x.value.size();return x;}
 size_t start=i;while(i<s.size()&&S("0123456789.eE+-").find(s[i])!=S::npos)++i;x.value=s.substr(start,i-start);if(!std::regex_match(x.value,std::regex("-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][+-]?[0-9]+)?")))fail("Invalid JSON number");x.kind=Json::number;return x;}
};
}
Json parse_json(const S& s){Parser p{s};auto x=p.parse(0);p.ws();if(p.i!=s.size())fail("Trailing JSON data");return x;}
}
