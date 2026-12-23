#include "common.hpp"
#include <cctype>
namespace ch {
namespace {
struct Node{bool list;size_t start=0,end=0;S raw;std::vector<Node> children;S value()const{if(list)fail("Expected DTA token");if(raw.size()>=2&&(raw[0]=='"'||raw[0]=='\''))return raw.substr(1,raw.size()-2);return raw;}};
bool space(char c){return c==' '||c=='\r'||c=='\n'||c=='\t'||c=='\f'||c=='\v';}
struct DParser{const S& s;size_t i=0;void skip(){while(i<s.size()){if(space(s[i]))++i;else if(s[i]==';'){while(i<s.size()&&s[i]!='\r'&&s[i]!='\n')++i;}else break;}}
Node one(unsigned depth){skip();if(i==s.size()||depth>128)fail("Incomplete or deeply nested DTA");size_t start=i;char c=s[i++];if(c=='('){Node n{true,start,0,"",{}};for(;;){skip();if(i==s.size())fail("Unbalanced DTA");if(s[i]==')'){n.end=++i;return n;}n.children.push_back(one(depth+1));}}if(c==')')fail("Unbalanced DTA");if(c=='"'||c=='\''){bool closed=false;while(i<s.size()){char a=s[i++];if(a=='\\'){if(i==s.size())fail("Incomplete DTA escape");++i;}else if(a==c){closed=true;break;}}if(!closed)fail("Unterminated DTA string");}else{while(i<s.size()&&!space(s[i])&&S("();'\"").find(s[i])==S::npos)++i;}return Node{false,start,i,s.substr(start,i-start),{}};}
Node root(){if(s.starts_with("\xef\xbb\xbf"))i=3;Node n{true,0,s.size(),"",{}};for(;;){skip();if(i==s.size())return n;n.children.push_back(one(0));}}
};
const Node& field(const Node& n,const S& key,size_t begin=1){const Node* result=nullptr;if(!n.list)fail("Expected DTA list");for(size_t i=begin;i<n.children.size();++i){auto& a=n.children[i];if(a.list&&!a.children.empty()&&!a.children.front().list&&a.children.front().value()==key){if(result)fail("Duplicate DTA field: "+key);result=&a;}}if(!result)fail("Missing DTA field: "+key);return *result;}
const Node& scalar(const Node& n){if(!n.list||n.children.size()!=2||n.children[1].list)fail("Expected scalar DTA field");return n.children[1];}
S like(const Node& n,const S& v,bool symbol=false){if(n.raw[0]=='"'||n.raw[0]=='\'')return n.raw.substr(0,1)+v+n.raw.substr(0,1);if(symbol&&!v.empty()&&std::all_of(v.begin(),v.end(),[](char c){return c>='0'&&c<='9';}))return "'"+v+"'";return v;}
S rename_component(const S& c,const S& old,const S& now){return c==old||c.starts_with(old+".")||c.starts_with(old+"_")?now+c.substr(old.size()):c;}
void copy_renamed(const P& src,const P& dst,const S& old,const S& now){if(!fs::create_directory(dst))fail("Renamed directory exists");std::set<S> names;for(auto& e:fs::directory_iterator(src)){auto n=rename_component(u8(e.path().filename()),old,now);safe_relative(n);if(!names.insert(fold(n)).second)fail("Renamed file collision: "+n);auto d=dst/path(n);if(linked(e.path()))fail("Linked RB3 asset");if(e.is_directory())copy_renamed(e.path(),d,old,now);else if(e.is_regular_file())fs::copy_file(e.path(),d);else fail("Special RB3 asset");}}
using Changes=std::map<std::pair<size_t,size_t>,S>;
void replace_paths(const Node& n,const S& old,const S& now,Changes& changes){if(n.list){for(auto& a:n.children)replace_paths(a,old,now,changes);return;}S p="songs/"+old+"/",v=n.value();if(!v.starts_with(p))return;auto tail=split(v.substr(p.size()),'/');for(auto& c:tail)c=rename_component(c,old,now);auto newpath="songs/"+now+"/"+join(tail,"/");safe_relative(newpath);changes[{n.start,n.end}]=like(n,newpath);}
}
std::map<S,S> normalize(const P& src,const P& dst,Opt title,Opt override_name){verify_tree(src);S raw=read(src/"songs.dta");auto root=DParser{raw}.root();if(root.children.empty())fail("No DTA entries");if((title||override_name)&&root.children.size()!=1)fail("A title or --shortname requires one song");std::map<S,S> mappings;std::set<S> used;Changes changes;V expected;
 for(auto& e:root.children){if(!e.list||e.children.empty()||e.children[0].list)fail("Unsupported DTA entry; use --keep-shortname");auto& p=scalar(field(field(e,"song"),"name"));auto parts=split(p.value(),'/');if(parts.size()!=3||parts[0]!="songs"||parts[1]!=parts[2]||!std::regex_match(parts[1],std::regex("[A-Za-z0-9_-]+")))fail("Unsupported song path in songs.dta");S old=parts[1],now=override_name?valid_shortname(*override_name):title_shortname(title?*title:decode_text(scalar(field(e,"name")).value()));
 if(!mappings.emplace(old,now).second||!used.insert(now).second)fail("Shortname collision: "+now);auto folder=src/path(old);if(!fs::is_directory(folder)||!nonempty(folder/path(old+".mid"))||!nonempty(folder/path(old+".mogg")))fail("Missing matching RB3 assets for "+old);
 auto& head=e.children[0];changes[{head.start,head.end}]=like(head,now,true);for(size_t i=1;i<e.children.size();++i)replace_paths(e.children[i],old,now,changes);if(!changes.contains({p.start,p.end}))fail("Missing path rewrite");expected.push_back("songs/"+now+"/"+now);}
 if(!fs::create_directory(dst))fail("Normalized directory exists");for(auto& [old,now]:mappings)copy_renamed(src/path(old),dst/path(now),old,now);
 for(auto i=changes.rbegin();i!=changes.rend();++i)raw.replace(i->first.first,i->first.second-i->first.first,i->second);auto check=DParser{raw}.root();V actual;for(auto& e:check.children)actual.push_back(scalar(field(field(e,"song"),"name")).value());if(actual!=expected)fail("Normalized DTA references mismatch");write(dst/"songs.dta",raw);return mappings;
}
void set_vocal_gender(const P& dta,const S& gender){
    if(gender!="male"&&gender!="female")
        fail("Invalid vocal gender");

    S raw=read(dta);
    auto root=DParser{raw}.root();

    if(root.children.size()!=1)
        fail("Vocal gender override requires one song");

    auto& entry=root.children[0];

    if(!entry.list||entry.children.empty()||entry.children[0].list)
        fail("Invalid DTA song entry");

    const Node* existing=nullptr;

    for(size_t i=1;i<entry.children.size();++i){
        auto& n=entry.children[i];

        if(n.list&&!n.children.empty()&&
           !n.children[0].list&&
           n.children[0].value()=="vocal_gender"){

            if(existing)
                fail("Duplicate vocal_gender field");

            existing=&n;
        }
    }

    if(existing){
        auto& value=scalar(*existing);
        raw.replace(value.start,value.end-value.start,
                    like(value,gender));
    }else{
        raw.insert(entry.end-1,
                   "\n   ('vocal_gender' '"+gender+"')\n");
    }

    auto check=DParser{raw}.root();

    if(scalar(field(check.children[0],"vocal_gender")).value()!=gender)
        fail("Vocal gender verification failed");

    write(dta,raw);
}

void verify_moggsong(const P& gp4,const V& songs){for(auto& name:songs){auto p=gp4/"songs"/path(name)/path(name+".moggsong");auto raw=read(p);auto root=DParser{raw}.root();if(scalar(field(root,"mogg_path",0)).value()!=name+".mogg"||scalar(field(root,"midi_path",0)).value()!=name+".rbmid")fail("MOGG/MIDI references mismatch: "+u8(p));}}
}
