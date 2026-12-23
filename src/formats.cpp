#include "common.hpp"
#include <expat.h>
namespace ch {
S Input::json()const{if(kind=="prepared")return obj({{"kind",q(kind)},{"song_folders",arr(songs)}});return obj({{"kind",q(kind)},{"name",q(name)},{"artist",q(artist)},{"chart",q(chart)},{"audio",arr(audio)}});}
static Input inspect_ch(const P& dir){std::map<S,P> files;for(auto& e:fs::directory_iterator(dir))if(e.is_regular_file()){auto k=fold(u8(e.path().filename()));if(!files.emplace(k,e.path()).second)fail("Duplicate case-insensitive filename: "+k);}
 Input x;x.kind="chps";x.folder=dir;x.name=u8(dir.filename());
 S section;bool found=false;for(auto line:split(decode_text(read(files.at("song.ini"),4*1024*1024)),'\n')){line=trim(line);if(line.empty()||line.front()=='#'||line.front()==';')continue;if(line.front()=='['&&line.back()==']'){section=lower(trim(line.substr(1,line.size()-2)));found|=section=="song";continue;}if(section!="song")continue;auto pos=line.find_first_of("=:");if(pos==S::npos)fail("Invalid song.ini field");auto k=lower(trim(line.substr(0,pos))),v=trim(line.substr(pos+1));if(k=="name")x.name=v;else if(k=="artist")x.artist=v;
else if(k=="vocal_gender"){
    auto gender=lower(trim(v));
    if(gender=="male"||gender=="female"){
        x.vocal_gender=gender;
    }else{
        x.vocal_gender.reset();
        std::cerr<<"Warning: Invalid vocal_gender; preserving Onyx default.\n";
    }
}}
 if(!found)fail("song.ini is missing a [song] section");
 V charts;for(auto k:{"notes.mid","notes.chart"})if(files.contains(k)&&nonempty(files.at(k)))charts.push_back(k);
 if(charts.empty())fail("Missing notes.mid or notes.chart");if(charts.size()>1)fail("Both notes.mid and notes.chart are present");
 auto chart=files.at(charts[0]);x.chart=u8(chart.filename());auto data=prefix(chart,65536);
 if(charts[0]=="notes.mid"){if(data.size()<14||data.substr(0,8)!=S("MThd\0\0\0\x06",8))fail("Invalid SMF header");}
 else if(data.find("[Song]")==S::npos||data.find("[SyncTrack]")==S::npos)fail("notes.chart must contain [Song] and [SyncTrack]");
 static const std::set<S> audio={".ogg",".mp3",".wav",".flac",".opus",".m4a"};for(auto& [k,p]:files)if(audio.contains(lower(u8(p.extension())))&&lower(u8(p.stem()))!="preview"&&nonempty(p))x.audio.push_back(u8(p.filename()));
 if(x.audio.empty())fail("No supported non-empty song audio was found");std::sort(x.audio.begin(),x.audio.end());return x;
}
Input inspect_input(const P& root){verify_tree(root);std::vector<P> ch,rb;for(auto& e:fs::recursive_directory_iterator(root)){auto n=fold(u8(e.path().filename()));if(n=="song.ini"&&nonempty(e.path()))ch.push_back(e.path().parent_path());if(n=="songs.dta"&&nonempty(e.path()))rb.push_back(e.path().parent_path());}
 if(ch.size()+rb.size()!=1)fail("Expected exactly one song project; found "+std::to_string(ch.size())+" CH/PS and "+std::to_string(rb.size())+" prepared folders.");
 if(!ch.empty())return inspect_ch(ch[0]);Input x;x.kind="prepared";x.folder=rb[0];if(!nonempty(x.folder/"songs.dta"))fail("Prepared folder requires lowercase songs.dta");for(auto& e:fs::directory_iterator(x.folder))if(e.is_directory()){S n=u8(e.path().filename());if(nonempty(e.path()/path(n+".mid"))&&nonempty(e.path()/path(n+".mogg")))x.songs.push_back(n);}
 if(x.songs.empty())fail("No RB3 song subdirectory with matching .mid and .mogg");std::sort(x.songs.begin(),x.songs.end());return x;
}
P input_root(const P& source,const P& work){if(fs::is_directory(source)){verify_tree(source);return source;}if(nonempty(source)&&lower(u8(source.extension()))==".zip"){auto out=work/"input";unzip(source,out);return out;}fail("Input must be a folder or ZIP: "+u8(source));}

// Edit only the ordinary block mapping emitted by Onyx. Preserve all unrelated
// YAML bytes; unsupported flow maps/anchors/complex keys are rejected, not guessed.
S add_target(const P& song,const S& magma){if(magma!="try"&&magma!="require")fail("Invalid Magma policy");auto raw=read(song,16*1024*1024);if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
 auto lines=split(raw,'\n');size_t start=lines.size(),end=lines.size();S rhs;bool top=false;
 static const std::regex key("^[A-Za-z_][A-Za-z0-9_-]*[ ]*:");
 for(size_t i=0;i<lines.size();++i){auto l=lines[i];if(l.starts_with("targets:")){if(start!=lines.size())fail("Duplicate YAML targets field");start=i;rhs=trim(l.substr(8));top=true;}
 else if(std::regex_search(l,key)){top=true;if(start!=lines.size()&&end==lines.size())end=i;}
 else if(!l.empty()&&l[0]!=' '&&l[0]!='\t'&&l[0]!='#'&&trim(l)!=""&&trim(l)!="---")fail("Unsupported top-level YAML layout");}
 if(!top)fail("Unexpected Onyx YAML format");S target="ch2gp4";std::set<S> keys;
 if(start!=lines.size()){if(end<start)fail("Unexpected YAML targets layout");auto comment=rhs.find('#');S val=trim(rhs.substr(0,comment));if(val.empty()||val=="{}"||val=="null"||val=="~"){size_t indent=0;for(size_t i=start+1;i<end;++i){auto t=trim(lines[i]);if(t.empty()||t[0]=='#')continue;auto n=lines[i].find_first_not_of(' ');if(n==0||n==S::npos||lines[i][n]=='\t')fail("Unsupported YAML target indentation");if(!indent)indent=n;if(n<indent)fail("Invalid YAML target indentation");if(n==indent){auto colon=t.find(':');if(colon==S::npos)fail("Unsupported YAML targets mapping");auto k=trim(t.substr(0,colon));if(k.size()>1&&((k.front()=='"'&&k.back()=='"')||(k.front()=='\''&&k.back()=='\'')))k=k.substr(1,k.size()-2);if(!std::regex_match(k,std::regex("[A-Za-z0-9_-]+"))||!keys.insert(k).second)fail("Unsupported/duplicate YAML target key");}}
 if(!val.empty()&&indent)fail("Unexpected YAML content after empty targets mapping");while(keys.contains(target))target+="_";if(!indent)indent=2;S sp(indent,' ');S added=sp+target+":\n"+sp+"  game: rb3\n"+sp+"  magma: "+magma;
 if(!val.empty())lines[start]="targets:"+(comment==S::npos?S{}:" "+rhs.substr(comment));lines.insert(lines.begin()+start+1,added);
 }else fail("Unsupported YAML targets flow mapping; expected empty or block mapping");
 }else{if(!lines.empty()&&lines.back().empty())lines.pop_back();lines.push_back("targets:\n  "+target+":\n    game: rb3\n    magma: "+magma);lines.push_back("");}
 write(song,join(lines,"\n"));return target;
}

namespace {
struct XNode {S name,text;std::map<S,S> attrs;std::vector<std::unique_ptr<XNode>> children;};
struct XState {std::unique_ptr<XNode> root;std::vector<XNode*> stack;XML_Parser parser;bool prohibited=false;};
void XMLCALL start(void* context,const XML_Char* name,const XML_Char** a){auto& s=*static_cast<XState*>(context);try{if(s.stack.size()>=64)fail("XML nesting limit");auto n=std::make_unique<XNode>();n->name=name;for(int i=0;a[i];i+=2)n->attrs[a[i]]=a[i+1];auto p=n.get();if(s.stack.empty())s.root=std::move(n);else s.stack.back()->children.push_back(std::move(n));s.stack.push_back(p);}catch(...){s.prohibited=true;XML_StopParser(s.parser,XML_FALSE);}}
void XMLCALL end(void* c,const XML_Char*){auto& s=*static_cast<XState*>(c);if(!s.stack.empty())s.stack.pop_back();}
void XMLCALL chars(void* c,const XML_Char* b,int n){auto& s=*static_cast<XState*>(c);try{if(!s.stack.empty())s.stack.back()->text.append(b,n);}catch(...){s.prohibited=true;XML_StopParser(s.parser,XML_FALSE);}}
void XMLCALL doctype(void* c,const XML_Char*,const XML_Char*,const XML_Char*,int){auto& s=*static_cast<XState*>(c);s.prohibited=true;XML_StopParser(s.parser,XML_FALSE);}
std::unique_ptr<XNode> xml(const S& raw){auto p=std::unique_ptr<std::remove_pointer_t<XML_Parser>,decltype(&XML_ParserFree)>(XML_ParserCreate(nullptr),XML_ParserFree);if(!p)fail("Cannot initialize XML parser");XState s{};s.parser=p.get();XML_SetUserData(p.get(),&s);XML_SetElementHandler(p.get(),start,end);XML_SetCharacterDataHandler(p.get(),chars);XML_SetStartDoctypeDeclHandler(p.get(),doctype);if(XML_Parse(p.get(),raw.data(),static_cast<int>(raw.size()),XML_TRUE)!=XML_STATUS_OK||!s.root||s.prohibited)fail("Invalid or prohibited GP4 XML");return std::move(s.root);}
const XNode& child(const XNode& node,const S& name){const XNode* result=nullptr;for(auto& c:node.children)if(c->name==name){if(result)fail("Duplicate GP4 XML element: "+name);result=c.get();}if(!result)fail("Missing GP4 XML element: "+name);return *result;}
S attr(const XNode& n,const S& k){auto it=n.attrs.find(k);if(it==n.attrs.end())fail("Missing GP4 attribute: "+k);return it->second;}
}
S GP4::json()const{return obj({{"content_id",q(cid)},{"songs",arr(songs)},{"referenced_files",std::to_string(refs)}});}
GP4 validate_gp4(const P& folder){verify_tree(folder);auto root=xml(read(folder/"project.gp4",16*1024*1024));if(root->name!="psproject")fail("Unexpected GP4 root");auto& volume=child(*root,"volume");if(trim(child(volume,"volume_type").text)!="pkg_ps4_ac_data")fail("Unexpected GP4 volume type");S cid=attr(child(volume,"package"),"content_id");if(!std::regex_match(cid,std::regex("UP8802-CUSA02084_00-[A-Z0-9]{16}")))fail("Invalid or unsupported (US CUSA02084 expected) Content ID");std::set<S> targets,songs;
 for(auto& f:child(*root,"files").children)if(f->name=="file"){auto target=fold(u8(safe_relative(attr(*f,"targ_path"))));auto local=folder/safe_relative(attr(*f,"orig_path"));if(!inside(local,folder)||!nonempty(local))fail("GP4 references missing or unsafe file: "+u8(local));if(!targets.insert(target).second)fail("Duplicate GP4 target: "+target);auto parts=split(target,'/');if(parts.size()==3&&parts[0]=="songs")songs.insert(parts[1]);}
 if(!targets.contains("sce_sys/param.sfo")||!targets.contains("sce_sys/icon0.png"))fail("Missing required sce_sys references");signature(folder/"sce_sys"/"param.sfo",S("\0PSF",4));signature(folder/"sce_sys"/"icon0.png",S("\x89PNG\r\n\x1a\n",8));if(songs.empty())fail("No songs referenced by GP4");
 for(auto& s:songs)for(auto ext:{".mogg",".mogg.dta",".moggsong",".rbmid_ps4",".rbsong",".songdta_ps4",".lipsync_ps4"})if(!targets.contains("songs/"+s+"/"+s+ext))fail("Missing GP4 song asset: "+s+ext);
 return {cid,V(songs.begin(),songs.end()),targets.size()};
}
}
