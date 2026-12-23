#include "settings.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace ch {
namespace {
using Ini = std::map<S,std::map<S,S>>;
constexpr std::uint64_t max_ini = 256 * 1024;
void check_text(const S& text) {
    // fold validates UTF-8; only use it for validation, not for paths.
    (void)fold(text);
    if (text.find('\0') != S::npos) fail("NUL in CH2PS4.ini");
}
void validate_value(const S& value) {
    check_text(value);
    if (value.find_first_of("\r\n") != S::npos) fail("Invalid line break in INI value");
    if (trim(value) != value) fail("Leading/trailing whitespace in INI value");
}
Ini read_ini(const P& file) {
    Ini ini;
    if (!path_exists(file)) return ini;
    if (linked(file)) fail("Refusing linked configuration file");
    auto raw = read(file,max_ini);
    if (raw.starts_with("\xef\xbb\xbf")) raw.erase(0,3);
    check_text(raw);
    S section;
    size_t line_no=0;
    for(auto line:split(raw,'\n')) {
        ++line_no; line=trim(line);
        if(line.empty()||line[0]==';'||line[0]=='#')continue;
        auto bad=[&]{fail("Invalid CH2PS4.ini at line "+std::to_string(line_no));};
        if(line[0]=='[') {
            if(line.size()<3||line.back()!=']')bad();
            section=lower(trim(line.substr(1,line.size()-2)));
            if(section.empty()||section.find_first_of("[]=")!=S::npos)bad();
            ini.try_emplace(section);continue;
        }
        auto eq=line.find('=');
        if(section.empty()||eq==S::npos)bad();
        auto key=lower(trim(line.substr(0,eq))),value=trim(line.substr(eq+1));
        if(key.empty()||key.find_first_of("[]")!=S::npos)bad();
        if(!ini[section].emplace(key,value).second)fail("Duplicate INI key: "+section+"."+key);
    }
    return ini;
}
S get(const Ini& ini,const S& section,const S& key,S fallback={}) {
    auto i=ini.find(section);if(i==ini.end())return fallback;
    auto j=i->second.find(key);return j==i->second.end()?fallback:j->second;
}
bool boolean(const Ini& ini,const S& section,const S& key,bool fallback) {
    auto v=lower(get(ini,section,key,fallback?"true":"false"));
    if(v=="true"||v=="1")return true;
    if(v=="false"||v=="0")return false;
    fail("Invalid boolean in CH2PS4.ini: "+section+"."+key);
}
void validate(const Settings& s) {
    valid_output_format(s.output_format);
    if(s.magma_mode!="try"&&s.magma_mode!="require")fail("MagmaMode requires try or require");
    for(auto* v:{&s.work_directory,&s.output_directory,&s.last_input_directory})validate_value(*v);
}
Settings from_ini(const Ini& ini) {
    Settings s;
    s.repair_harm2=boolean(ini,"conversion","repairharm2",true);
    s.magma_mode=lower(get(ini,"conversion","magmamode","try"));
    s.output_format=lower(get(ini,"conversion","outputformat","gp4"));
    s.keep_work=boolean(ini,"conversion","keepwork",false);
    s.work_directory=get(ini,"paths","workdirectory");
    s.output_directory=get(ini,"paths","outputdirectory");
    s.remember_last_directory=boolean(ini,"gui","rememberlastdirectory",true);
    s.last_input_directory=get(ini,"gui","lastinputdirectory");
    validate(s);return s;
}
void set(Ini& ini,const S& section,const S& key,const S& value) {
    validate_value(value);ini[section][key]=value;
}
S render(const Ini& ini) {
    // Unknown keys and sections are retained, with normalized names.
    S raw="; CH2PS4 portable settings (UTF-8)\n";
    for(auto& [section,keys]:ini) {
        raw+="\n["+section+"]\n";
        for(auto& [key,value]:keys)raw+=key+"="+value+"\n";
    }
    return raw;
}
}
S valid_output_format(const S& value){
    if(value!="gp4"&&value!="pkg"&&value!="both")fail("Output format must be gp4, pkg or both");
    return value;
}
P settings_path(){return executable_location().parent_path()/"CH2PS4.ini";}
Settings load_settings(const P& file){return from_ini(read_ini(file));}
void save_settings(const P& file,const Settings& s) {
    validate(s);
    auto target=fs::absolute(file);
    if(linked(target))fail("Refusing linked configuration file");
    auto ini=read_ini(target);(void)from_ini(ini); // never clobber malformed known values
    set(ini,"conversion","repairharm2",s.repair_harm2?"true":"false");
    set(ini,"conversion","magmamode",s.magma_mode);
    set(ini,"conversion","outputformat",s.output_format);
    set(ini,"conversion","keepwork",s.keep_work?"true":"false");
    set(ini,"paths","workdirectory",s.work_directory);
    set(ini,"paths","outputdirectory",s.output_directory);
    set(ini,"gui","rememberlastdirectory",s.remember_last_directory?"true":"false");
    set(ini,"gui","lastinputdirectory",s.remember_last_directory?s.last_input_directory:S{});
    auto raw=render(ini);if(raw.size()>max_ini)fail("Configuration exceeds size limit");
    Temp stage(target.parent_path(),false,".ch2gp4-ini-");
    auto ready=stage.dir/"settings.ini";write(ready,raw);
    if(linked(target))fail("Refusing linked configuration file");
#ifdef _WIN32
    if(!MoveFileExW(ready.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        fail("Cannot save CH2PS4.ini (Windows error "+std::to_string(GetLastError())+")");
#else
    fs::rename(ready,target);
#endif
}
P settings_directory(const P& file,const S& value) {
    if(value.empty())return {};
    auto p=path(value);
    if(!p.is_absolute())p=fs::absolute(file).parent_path()/p;
    return canonical_abs(p);
}
P configured_work_directory(const P& file,const Settings& s) {
    return s.work_directory.empty()?canonical_abs(fs::absolute(file).parent_path()/"work"):
                                    settings_directory(file,s.work_directory);
}
ConversionPreferences resolve_preferences(const Settings& s,const P& file,
    std::optional<bool> repair,Opt magma,std::optional<P> work,bool no_keep) {
    validate(s);
    if(work&&no_keep)fail("--keep-work conflicts with --no-keep-work");
    ConversionPreferences result;
    result.output_format=s.output_format;
    result.repair_harm2=repair.value_or(s.repair_harm2);
    result.magma_mode=magma.value_or(s.magma_mode);
    if(result.magma_mode!="try"&&result.magma_mode!="require")fail("--magma requires try or require");
    if(work)result.keep_work=canonical_abs(*work);
    else if(!no_keep&&s.keep_work)result.keep_work=configured_work_directory(file,s);
    return result;
}
V gui_convert_args(const P& input,const P& output,const S& shortname,const Settings& s,const P& file) {
    if(input.empty()||output.empty())fail("Select input and a new output path.");
    auto p=resolve_preferences(s,file);
    V args={"convert",u8(canonical_abs(input)),u8(canonical_abs(output)),"--no-config",
        p.repair_harm2?"--repair-harm2":"--no-repair-harm2","--magma",p.magma_mode,"--format",p.output_format};
    if(!shortname.empty()) {
        auto name=shortname;if(name.starts_with("cu_"))name=name.substr(3);
        valid_shortname(name);args.insert(args.end(),{"--shortname",shortname});
    }
    if(p.keep_work){args.push_back("--keep-work");args.push_back(u8(*p.keep_work));}
    else args.push_back("--no-keep-work");
    return args;
}
std::wstring quote_windows_arg(const std::wstring& arg) {
    std::wstring out=L"\"";size_t slash=0;
    for(wchar_t c:arg){
        if(c==L'\\'){++slash;continue;}
        if(c==L'"'){out.append(2*slash+1,L'\\');out+=c;}
        else{out.append(slash,L'\\');out+=c;}slash=0;
    }
    out.append(2*slash,L'\\');return out+L'"';
}
}
