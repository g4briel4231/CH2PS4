#include "common.hpp"
#include "midi.hpp"
#include "settings.hpp"
#include <cstdlib>
namespace ch {
namespace {
const V dlls={"LibForge.dll","GameArchives.dll","DtxCS.dll","MidiCS.dll","LibOrbisPkg.dll"};
constexpr auto png="\x89PNG\r\n\x1a\n";
P base(){return executable_location().parent_path();}
P bundled_core(){return base()/"core";}
P bundled_onyx(){return base()/"tools"/"onyx";}
bool windows_host(){
#ifdef _WIN32
 return true;
#else
 return false;
#endif
}
const Json& hash_map(const Json& j){auto& m=j.at("sha256");if(m.kind!=Json::object||m.members.empty())fail("Invalid SHA-256 manifest");return m;}
void verify_hash(const P& file,const Json& expected){auto h=expected.str();if(linked(file)||!fs::is_regular_file(file)||!std::regex_match(h,std::regex("[a-f0-9]{64}"))||sha256(file)!=h)fail("Bundle integrity check failed: "+u8(file));}
struct Bundle{P exe;size_t count;S source;S json()const{return obj({{"entrypoint",q(u8(exe))},{"files_verified",std::to_string(count)},{"source_name",q(source)}});}};
Bundle verify_onyx(const P& dir){verify_tree(dir);auto j=parse_json(read(dir/".ch2gp4-onyx.json",8*1024*1024));auto& fmt=j.at("format");if(fmt.kind!=Json::number||fmt.value!="1")fail("Invalid Onyx manifest version");auto& hashes=hash_map(j);S entry=j.at("entrypoint").str();P exe=dir/safe_relative(entry);if(lower(u8(exe.filename()))!="onyx.exe"||!hashes.members.contains(entry))fail("Invalid Onyx bundle entry point");
 std::set<S> paths;for(auto& [k,v]:hashes.members){auto rel=safe_relative(k);if(!paths.insert(fold(u8(rel))).second)fail("Duplicate Onyx manifest path");auto p=dir/rel;if(!inside(p,dir))fail("Unsafe Onyx manifest path");verify_hash(p,v);}
 // Reject extra files in the executable tree as well (unexpected DLLs/resources).
 for(auto& e:fs::recursive_directory_iterator(dir))if(e.is_regular_file()){auto rel=u8(e.path().lexically_relative(dir));if(rel!=".ch2gp4-onyx.json"&&!hashes.members.contains(rel))fail("Unlisted Onyx file: "+rel);}
 signature(exe,"MZ");auto s=j.members.find("source_name");return {exe,hashes.members.size(),s==j.members.end()?S{}:s->second.str()};}
std::map<S,S> verify_core(const P& dir){verify_tree(dir);auto j=parse_json(read(dir/"manifest.json"));if(j.at("core_version").str()!="0.1")fail("Invalid core version");auto& hashes=hash_map(j);V files=dlls;files.push_back("CH2GP4.exe");files.push_back("icon0.png");if(hashes.members.size()!=files.size())fail("Invalid core file list");for(auto& f:files){verify_hash(dir/path(f),hashes.at(f));signature(dir/path(f),f=="icon0.png"?S(png,8):S("MZ"));}
 return {{"core_version",q("0.1")},{"files_verified",std::to_string(files.size())},{"core_executable",q(u8(dir/"CH2GP4.exe"))}};}
std::vector<P> portable_candidates(){std::vector<P> out;for(auto dir:{home()/"Downloads"/"RB4PC"/"onyx",home()/"Downloads"})if(fs::is_directory(dir)){std::vector<P> group;for(auto& e:fs::directory_iterator(dir)){auto n=u8(e.path().filename());if(n.starts_with("onyx-command-line-")&&n.ends_with("-windows-x64")&&nonempty(e.path()/"onyx.exe"))group.push_back(e.path()/"onyx.exe");}std::sort(group.rbegin(),group.rend());out.insert(out.end(),group.begin(),group.end());}return out;}
P find_onyx(const P& dir){std::vector<P> found;for(auto& e:fs::recursive_directory_iterator(dir))if(lower(u8(e.path().filename()))=="onyx.exe"&&nonempty(e.path()))found.push_back(e.path());if(found.size()!=1)fail("Expected exactly one Windows onyx.exe");signature(found[0],"MZ");return found[0];}
Bundle setup_onyx(Opt arg){auto dest=bundled_onyx();if(path_exists(dest))fail("Onyx directory already exists; refusing overwrite: "+u8(dest));P src;if(arg)src=canonical_abs(path(*arg));else{auto c=portable_candidates();if(c.empty())fail("Provide the complete portable Onyx folder or ZIP");src=c.front().parent_path();}if(nonempty(src)&&lower(u8(src.filename()))=="onyx.exe")src=src.parent_path();if(fs::is_directory(src)&&inside(dest,src))fail("Onyx destination lies inside source directory");Temp stage(dest.parent_path());auto tree=stage.dir/"dist";
 if(fs::is_directory(src))copy_tree(src,tree);else if(nonempty(src)&&lower(u8(src.extension()))==".zip")unzip(src,tree);else fail("Onyx source must be a complete directory or ZIP");auto exe=find_onyx(tree);if(path_exists(tree/".ch2gp4-onyx.json"))fail("Source already contains Onyx manifest");std::map<S,S> hashes;for(auto& e:fs::recursive_directory_iterator(tree))if(e.is_regular_file())hashes.emplace(u8(e.path().lexically_relative(tree)),q(sha256(e.path())));auto rel=exe.lexically_relative(tree);write(tree/".ch2gp4-onyx.json",obj({{"format","1"},{"entrypoint",q(u8(rel))},{"source_name",q(u8(src.filename()))},{"sha256",obj(hashes)}}));auto v=verify_onyx(tree);publish(tree,dest);v.exe=dest/rel;return v;}
std::pair<P,S> resolve_onyx(Opt override_path={}){if(override_path)return {require_exe(*override_path),"explicit"};
 if(windows_host()){if(path_exists(bundled_onyx()))return {verify_onyx(bundled_onyx()).exe,"bundled"};auto c=portable_candidates();if(!c.empty())return {canonical_abs(c[0]),"detected portable"};}
 if(auto p=find_exe("onyx"))return {*p,"PATH"};if(windows_host()){
#ifdef _WIN32
 for(auto key:{L"ProgramFiles",L"ProgramFiles(x86)"})if(auto v=_wgetenv(key)){auto p=P(v)/"OnyxToolkit"/"onyx.exe";if(nonempty(p))return {p,"installed"};}
#endif
 }if(!windows_host()&&path_exists(bundled_onyx()))fail("Bundled Onyx is Windows x64 only; use --onyx with a native executable");fail("Onyx CLI not found; use --onyx or setup-onyx");}
void doctor(){auto m=verify_core(bundled_core());m["ch2ps4_version"]=q(version);m["pkg_support"]=q("experimental");m["pkg_backend"]=nonempty(bundled_core()/"CH2PS4Pkg.exe")?q(u8(bundled_core()/"CH2PS4Pkg.exe")):"null";m["implementation"]=q("C++23");m["core_mode"]=q("bundled");m["runtime"]=q(windows_host()?"Windows .NET Framework (execution not tested)":find_exe("mono")?"Mono found (execution not tested)":"Mono not found");auto onpath=find_exe("onyx");m["onyx_on_path"]=onpath?q(u8(*onpath)):"null";m["onyx_bundle"]=path_exists(bundled_onyx())?verify_onyx(bundled_onyx()).json():"null";try{auto [exe,mode]=resolve_onyx();m["onyx"]=obj({{"path",q(u8(exe))},{"mode",q(mode)},{"execution_tested","false"}});}catch(const std::exception& e){m["onyx"]=obj({{"path","null"},{"note",q(e.what())}});}std::cout<<obj(m)<<std::endl;}
std::pair<P,P> get_core(Opt arg,const P& work,Opt ico){P core;if(!arg){verify_core(bundled_core());core=bundled_core()/"CH2GP4.exe";}else{P dir=canonical_abs(path(*arg));if(nonempty(dir)&&lower(u8(dir.extension()))==".zip"){auto tmp=work/"legacy";unzip(dir,tmp);dir=tmp;}if(!fs::is_directory(dir))fail("External --legacy must be ZIP or folder");verify_tree(dir);std::vector<P> found;for(auto& e:fs::recursive_directory_iterator(dir))if(u8(e.path().filename())=="CH2GP4.exe"&&nonempty(e.path()))found.push_back(e.path());if(found.size()!=1)fail("Expected exactly one legacy CH2GP4.exe");core=found[0];for(auto& f:dlls)if(!nonempty(core.parent_path()/path(f)))fail("Missing legacy dependency: "+f);}
 auto icon=ico?canonical_abs(path(*ico)):core.parent_path()/"icon0.png";signature(icon,S(png,8));return {core,icon};}
P prepare(const P& folder,const P& work,const P& onyx,const S& magma,bool repair_harm2){auto source=work/"source";copy_tree(folder,source);std::vector<P> rename;for(auto& e:fs::directory_iterator(source))if(e.is_regular_file()){auto n=u8(e.path().filename()),k=lower(n);if(n!=k&&(k=="song.ini"||k=="notes.mid"||k=="notes.chart"))rename.push_back(e.path());}for(auto& p:rename){auto n=u8(p.filename());auto tmp=source/path(".ch2gp4-rename-"+n);if(path_exists(tmp))fail("Temporary rename collision");fs::rename(p,tmp);fs::rename(tmp,source/path(lower(n)));}
 // Apply the compatibility repair only to the temporary CH/PS source copy.
 if(repair_harm2&&nonempty(source/"notes.mid")){
     auto midi=source/"notes.mid";
     constexpr std::uint64_t repair_limit=64ULL*1024*1024;
     if(fs::file_size(midi)>repair_limit){
         std::cerr<<"Warning: HARM2 repair skipped: MIDI exceeds size limit.\n";
     }else{
         auto result=repair_harm2_phrases(read(midi,repair_limit));
         if(result.status==Harm2Status::repaired){
             write(midi,result.midi);
             std::cout<<"HARM2 phrase repair: added "<<result.phrases
                      <<" note-105 phrases; "<<result.harm2_notes<<" HARM2 and "
                      <<result.harm3_notes<<" HARM3 notes covered."<<std::endl;
         }else if(result.status==Harm2Status::skipped){
             std::cerr<<"Warning: HARM2 repair skipped: "<<result.message
                      <<". Original MIDI retained.\n";
         }
     }
 }
 auto project=work/"onyx-project",con=work/"song_rb3con",extracted=work/"rb3-extracted";run({onyx,"import",source/"song.ini","--to",project},onyx.parent_path());auto target=add_target(project/"song.yml",magma);run({onyx,"build",project/"song.yml","--target",path(target),"--to",con},onyx.parent_path());if(!nonempty(con))fail("Onyx did not produce a CON");run({onyx,"extract",con,"--to",extracted},onyx.parent_path());auto info=inspect_input(extracted);if(info.kind!="prepared")fail("Onyx extraction did not produce RB3 files");return info.folder;}
struct Args{V pos;std::map<S,S> opts;std::set<S> flags;Opt get(const S& k)const{auto i=opts.find(k);return i==opts.end()?Opt{}:Opt{i->second};}};
Args parse_args(const V& argv,size_t start){Args a;bool literal=false;for(size_t i=start;i<argv.size();++i){auto s=argv[i];if(!literal&&s=="--"){literal=true;continue;}if(literal||!s.starts_with("--")){a.pos.push_back(s);continue;}auto eq=s.find('=');auto key=s.substr(0,eq);if(std::set<S>{"--keep-shortname","--no-repair-harm2","--repair-harm2","--no-keep-work","--no-config"}.contains(key)){if(eq!=S::npos||!a.flags.insert(key).second)fail("Invalid flag: "+s);continue;}
 if(!std::set<S>{"--onyx","--legacy","--mono","--icon","--magma","--shortname","--keep-work","--config","--format"}.contains(key))fail("Unknown option: "+s);S v;if(eq!=S::npos)v=s.substr(eq+1);else{if(i+1==argv.size()||argv[i+1].starts_with("--"))fail("Missing argument for "+key);v=argv[++i];}if(v.empty()||!a.opts.emplace(key,v).second)fail("Invalid or duplicate option: "+key);}
 return a;}
P package_backend(const std::optional<P>& test_backend){
 if(test_backend)return canonical_abs(*test_backend); // internal regression-test seam, not a CLI option
 if(!windows_host())fail("Experimental PKG backend is currently supported on Windows only");
 verify_core(bundled_core());auto p=bundled_core()/"CH2PS4Pkg.exe";
 signature(p,"MZ");return p;
}
void build_pkg(const P& backend,const P& gp4,const P& pkg,const S& cid){
 std::cout<<"Experimental PS4 PKG output (physical console compatibility not yet tested)."<<std::endl;
 run({backend,"pack",gp4,pkg,path(cid)},backend.parent_path());
 signature(pkg,S("\x7f""CNT",4));
}
void pack(const P& gp4,const P& output,const std::optional<P>& test_backend){
 auto dir=canonical_abs(gp4),out=canonical_abs(output);
 if(lower(u8(out.extension()))!=".pkg"||path_exists(out)||!fs::is_directory(out.parent_path())||inside(out,dir))
     fail("Select a new .pkg file outside the GP4 folder, with an existing parent");
 auto result=validate_gp4(dir);verify_moggsong(dir,result.songs);
 auto backend=package_backend(test_backend);
 Temp stage(out.parent_path(),false,".ch2ps4-pkg-");auto pkg=stage.dir/"song.pkg";
 build_pkg(backend,dir,pkg,result.cid);
 auto hash=sha256(pkg);publish(pkg,out);
 std::cout<<"PKG saved to: "<<u8(out)<<"\nSHA256: "<<hash<<std::endl;
}
void convert(const Args& args,const std::optional<P>& test_backend){if(args.pos.size()!=2)fail("Usage: CH2PS4 convert INPUT OUTPUT [options]");auto shortname=args.get("--shortname");
if(shortname){
    if(shortname->starts_with("cu_"))
        *shortname=shortname->substr(3);

    *shortname=valid_shortname(*shortname);
}if(shortname&&args.flags.contains("--keep-shortname"))fail("--shortname conflicts with --keep-shortname");if(args.flags.contains("--repair-harm2")&&args.flags.contains("--no-repair-harm2"))fail("Conflicting HARM2 repair options");
 auto config_arg=args.get("--config");bool no_config=args.flags.contains("--no-config");
 if(no_config&&config_arg)fail("--config conflicts with --no-config");
 auto config_file=config_arg?canonical_abs(path(*config_arg)):settings_path();
 if(config_arg&&!path_exists(config_file))fail("Configuration file not found: "+u8(config_file));
 auto settings=no_config?Settings{}:load_settings(config_file);
 std::optional<bool> repair;if(args.flags.contains("--repair-harm2"))repair=true;else if(args.flags.contains("--no-repair-harm2"))repair=false;
 auto keep_arg=args.get("--keep-work");
 auto prefs=resolve_preferences(settings,config_file,repair,args.get("--magma"),keep_arg?std::optional<P>(path(*keep_arg)):std::nullopt,args.flags.contains("--no-keep-work"));
 auto magma=prefs.magma_mode;
 auto format=valid_output_format(args.get("--format").value_or(prefs.output_format));
 std::optional<P> packer; if(format!="gp4")packer=package_backend(test_backend);
 auto input=canonical_abs(path(args.pos[0])),out=canonical_abs(path(args.pos[1]));if(format=="pkg"&&lower(u8(out.extension()))!=".pkg")fail("PKG output must have a .pkg extension");if(path_exists(out))fail("Output already exists: "+u8(out));if(!fs::is_directory(out.parent_path()))fail("Output parent must exist");if(fs::is_directory(input)&&inside(out,input))fail("Output must be outside source");
 auto keep=prefs.keep_work;P parent=keep?*keep:fs::temp_directory_path();if(keep&&fs::is_directory(input)&&inside(parent,input))fail("Work must be outside source");Temp work(parent,bool(keep));if(keep)std::cout<<"Intermediate files: "<<u8(work.dir)<<std::endl;
 auto info=inspect_input(input_root(input,work.dir));std::cout<<info.json()<<std::endl;auto [core,icon]=get_core(args.get("--legacy"),work.dir,args.get("--icon"));auto folder=info.folder;std::cout<<"Conversion core: "<<u8(core)<<std::endl;
 if(info.kind=="chps"){auto [onyx,mode]=resolve_onyx(args.get("--onyx"));std::cout<<"Onyx CLI: "<<mode<<" ("<<u8(onyx)<<")"<<std::endl;folder=prepare(folder,work.dir,onyx,magma,prefs.repair_harm2);

if(info.vocal_gender){
    set_vocal_gender(folder/"songs.dta",*info.vocal_gender);
    std::cout<<"Vocal gender override: "
             <<*info.vocal_gender<<std::endl;
}}
 std::optional<V> expected;if(!args.flags.contains("--keep-shortname")){auto normalized=work.dir/"normalized-songs";auto map=normalize(folder,normalized,info.kind=="chps"?Opt(info.name):Opt{},shortname);std::map<S,S> js;V names;for(auto& [old,name]:map){js[old]=q(name);names.push_back(name);}std::sort(names.begin(),names.end());expected=names;std::cout<<"Shortname mapping: "<<obj(js)<<std::endl;folder=normalized;}
 Temp stage(out.parent_path(),false,".ch2gp4-");auto generated=stage.dir/"gp4";std::vector<P> command;if(!windows_host()||args.get("--mono"))command.push_back(require_exe(args.get("--mono").value_or("mono")));command.insert(command.end(),{core,folder,generated,icon});run(command,core.parent_path());auto result=validate_gp4(generated);if(expected){
    V expected_gp4 = *expected;

    for(auto& name : expected_gp4){
        if(!name.starts_with("cu_"))
            name = "cu_" + name;
    }

    std::sort(expected_gp4.begin(), expected_gp4.end());

    if(result.songs != expected_gp4)
        fail("GP4 shortnames do not match normalized input");

    verify_moggsong(generated, expected_gp4);
}
 if(format!="gp4"&&!expected)verify_moggsong(generated,result.songs);
 std::cout<<result.json()<<std::endl;
 if(format=="gp4"){publish(generated,out);std::cout<<"GP4 project saved to: "<<u8(out)<<std::endl;return;}
 if(format=="pkg"){
     auto pkg=stage.dir/"song.pkg";
     build_pkg(*packer,generated,pkg,result.cid);
     auto hash=sha256(pkg);
     publish(pkg,out);
     std::cout<<"PKG saved to: "<<u8(out)<<"\nSHA256: "<<hash<<std::endl;
 }else{
     auto bundle=stage.dir/"bundle";
     fs::create_directory(bundle);
     auto pkg=bundle/path(result.cid+".pkg");
     build_pkg(*packer,generated,pkg,result.cid);
     auto hash=sha256(pkg);
     fs::rename(generated,bundle/"gp4");
     publish(bundle,out);
     std::cout<<"GP4 + PKG saved to: "<<u8(out)<<"\nSHA256 (PKG): "<<hash<<std::endl;
 }
}
void help(){std::cout<<"CH2PS4 "<<version<<" (C++23)\n"
 "  CH2PS4 --version\n"
 "  CH2PS4 inspect INPUT\n"
 "  CH2PS4 doctor\n"
 "  CH2PS4 setup-onyx [SOURCE]\n"
 "  CH2PS4 validate GP4_FOLDER\n"
 "  CH2PS4 pack GP4_FOLDER OUTPUT.pkg\n"
 "  CH2PS4 validate-pkg FILE.pkg\n"
 "  CH2PS4 convert INPUT OUTPUT [--onyx FILE] [--legacy ZIP_OR_DIR]\n"
 "       [--shortname NAME | --keep-shortname] [--keep-work DIR]\n"
 "       [--icon PNG] [--magma try|require] [--mono FILE]\n"
 "       [--repair-harm2 | --no-repair-harm2] [--no-keep-work]\n"
 "       [--config FILE | --no-config] [--format gp4|pkg|both]\n"
 "       PKG output is experimental; both publishes a folder containing gp4/ and CONTENT_ID.pkg.\n";}
}
int entry(const V& argv,std::optional<P> test_backend){try{if(argv.size()<2||argv[1]=="--help"||argv[1]=="-h"){help();return 0;}if(argv[1]=="--version"&&argv.size()==2){std::cout<<version<<std::endl;return 0;}auto cmd=argv[1];if(argv.size()==3&&(argv[2]=="--help"||argv[2]=="-h")){help();return 0;}if(cmd=="convert"){convert(parse_args(argv,2),test_backend);return 0;}if(cmd=="pack"&&argv.size()==4){pack(path(argv[2]),path(argv[3]),test_backend);return 0;}if(cmd=="validate-pkg"&&argv.size()==3){auto p=canonical_abs(path(argv[2]));signature(p,S("\x7f""CNT",4));auto backend=package_backend(test_backend);run({backend,"validate",p},backend.parent_path());std::cout<<"SHA256: "<<sha256(p)<<std::endl;return 0;}if(cmd=="doctor"&&argv.size()==2){doctor();return 0;}if(cmd=="setup-onyx"&&argv.size()<=3){std::cout<<setup_onyx(argv.size()==3?Opt(argv[2]):Opt{}).json()<<std::endl;return 0;}if(cmd=="inspect"&&argv.size()==3){Temp w;std::cout<<inspect_input(input_root(canonical_abs(path(argv[2])),w.dir)).json()<<std::endl;return 0;}if(cmd=="validate"&&argv.size()==3){std::cout<<validate_gp4(canonical_abs(path(argv[2]))).json()<<std::endl;return 0;}fail("Unknown command or invalid arguments. Use --help.");}catch(const std::exception& e){std::cerr<<"CH2PS4 error: "<<e.what()<<std::endl;return 1;}}
}
