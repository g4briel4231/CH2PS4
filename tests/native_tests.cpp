#include "fixtures.hpp"
#include "midi_fixtures.hpp"
using namespace ch;
static void require(bool x,const S& what){if(!x)fail("Assertion failed: "+what);}
static void reject(auto f){try{f();}catch(const std::exception&){return;}fail("Expected failure");}
static int suite(const V& a){if(a.size()!=2)return 2;P mock=canonical_abs(path(a[1]));Temp w;size_t pass=0,errors=0;auto test=[&](S name,auto f){try{auto d=w.dir/path("t"+std::to_string(pass+errors));fs::create_directory(d);f(d);++pass;std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++errors;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
test("unicode shortnames",[](P){require(title_shortname("Zóio De Lula")=="zoiodelula","accent");require(title_shortname("Straße")=="strasse","casefold");require(title_shortname("Ｆｕｌｌ")=="full","NFKD");require(title_shortname("ABCDEFGHIJKLMNOPQRSTUVWXYZxxx")=="abcdefghijklmnopqrstuvwxyz","length");reject([]{title_shortname("CON");});});
test("CP1252 metadata",[](P d){fixtures::ch_song(d/"ch","Z\xf3io De Lula");auto i=inspect_input(d);require(i.name=="Zóio De Lula","CP1252");});
test("MIDI and folder",[](P d){fixtures::ch_song(d/path("Música"),"Zóio De Lula",true);auto i=inspect_input(d);require(i.kind=="chps"&&i.chart=="notes.mid","MIDI");});
test("chart inspection",[](P d){fixtures::ch_song(d/"ch");auto i=inspect_input(d);require(i.chart=="notes.chart"&&i.audio==V{"song.opus"},"chart");});
test("missing audio rejection",[](P d){fixtures::ch_song(d/"ch");fs::remove(d/"ch"/"song.opus");reject([&]{inspect_input(d);});});
test("ambiguous chart rejection",[](P d){fixtures::ch_song(d/"ch");write(d/"ch"/"notes.mid","x");reject([&]{inspect_input(d);});});
test("multiple songs rejection",[](P d){fixtures::ch_song(d/"a");fixtures::ch_song(d/"b");reject([&]{inspect_input(d);});});
test("nested UTF-8 ZIP",[](P d){auto z=d/"in.zip";fixtures::zip(z,{{"Música/song.ini","[song]\nname = Zóio De Lula\n"},{"Música/notes.chart","[Song]\n[SyncTrack]"},{"Música/song.ogg","test"}});unzip(z,d/"unzip");require(inspect_input(d/"unzip").name=="Zóio De Lula","zip metadata");});
test("ZIP traversal",[](P d){fixtures::zip(d/"in.zip",{{"../escape","bad"}});reject([&]{unzip(d/"in.zip",d/"unzip");});require(!path_exists(d/"escape"),"no traversal");});
test("ZIP duplicate",[](P d){fixtures::zip(d/"in.zip",{{"folder/a","x"},{"folder/a","x"}});reject([&]{unzip(d/"in.zip",d/"unzip");});});
test("ZIP case conflict",[](P d){fixtures::zip(d/"in.zip",{{"Folder/a","x"},{"folder/b","x"}});reject([&]{unzip(d/"in.zip",d/"unzip");});});
test("Windows path safety",[](P){for(auto s:{"C:/test","../test","foo/CON.txt","foo/a.","foo//a","foo/..","/absolute"})reject([&]{safe_relative(s);});});
test("prepared inspection",[](P d){fixtures::rb(d/"songs");auto i=inspect_input(d);require(i.kind=="prepared"&&i.songs==V{"old"},"prepared");});
test("DTA rename and byte preservation",[](P d){fixtures::rb(d/"songs");auto old=read(d/"songs"/"songs.dta");auto m=normalize(d/"songs",d/"new",{},{});require(m.at("old")=="zoiodelula","mapping");auto now=read(d/"new"/"songs.dta");require(now.find("(song_id 652780576)")!=S::npos&&now.find("(artist \"old\")")!=S::npos&&now.find("songs/zoiodelula/zoiodelula")!=S::npos&&now.find("; preserve old")!=S::npos,"DTA refs and metadata");require(read(d/"new"/"zoiodelula"/"zoiodelula.mid")=="MIDI synthetic","asset bytes");require(nonempty(d/"new"/"zoiodelula"/"gen"/"zoiodelula_keep.png_xbox"),"art renamed");require(read(d/"songs"/"songs.dta")==old,"original untouched");});
test("DTA explicit numeric shortname",[](P d){fixtures::rb(d/"songs");normalize(d/"songs",d/"new",{},"1234");require(read(d/"new"/"songs.dta").find("'1234'")!=S::npos,"quoted numeric head");});
test("DTA invalid syntax",[](P d){fixtures::rb(d/"songs");write(d/"songs"/"songs.dta","(old (name \"unclosed)");reject([&]{normalize(d/"songs",d/"new",{},{});});});
test("DTA collisions",[](P d){fixtures::rb(d/"songs","Same","one");auto first=read(d/"songs"/"songs.dta");fixtures::rb(d/"songs","Same","two");write(d/"songs"/"songs.dta",first+read(d/"songs"/"songs.dta"));reject([&]{normalize(d/"songs",d/"new",{},{});});require(!path_exists(d/"new"),"reject before writing");});
test("GP4 validation",[](P d){fixtures::gp4(d/"out","test");auto g=validate_gp4(d/"out");require(g.songs==V{"test"}&&g.refs==9,"GP4");verify_moggsong(d/"out",g.songs);});
test("GP4 missing asset",[](P d){fixtures::gp4(d/"out","test");fs::remove(d/"out"/"songs"/"test"/"test.mogg");reject([&]{validate_gp4(d/"out");});});
test("GP4 rejects DTD",[](P d){fixtures::gp4(d/"out","test");auto f=d/"out"/"project.gp4";write(f,"<!DOCTYPE psproject SYSTEM \"file:///none\">"+read(f));reject([&]{validate_gp4(d/"out");});});
test("GP4 rejects tampered paths",[](P d){fixtures::gp4(d/"out","test");auto f=d/"out"/"project.gp4";auto s=read(f);s.insert(s.find("</files>"),"<file targ_path=\"../bad\" orig_path=\"sce_sys/icon0.png\"/>");write(f,s);reject([&]{validate_gp4(d/"out");});});
test("YAML empty targets",[](P d){auto f=d/"song.yml";write(f,"metadata: {}\ntargets: {}\nparts: {}\n");require(add_target(f,"try")=="ch2gp4","target");auto s=read(f);require(s.find("  ch2gp4:\n    game: rb3\n    magma: try")!=S::npos&&s.find("parts: {}")!=S::npos,"yaml");});
test("YAML existing target",[](P d){auto f=d/"song.yml";write(f,"metadata: {}\ntargets:\n  ch2gp4:\n    game: rb3\n  other: {}\nplans: {}\n");require(add_target(f,"require")=="ch2gp4_","unique target");require(read(f).find("magma: require")!=S::npos,"magma");});
test("YAML missing targets",[](P d){auto f=d/"song.yml";write(f,"metadata: {}\n");require(add_target(f,"try")=="ch2gp4","target");});
test("YAML unsupported flow mapping",[](P d){auto f=d/"song.yml";S raw="targets: {other: {game: rb3}}\n";write(f,raw);reject([&]{add_target(f,"try");});require(read(f)==raw,"no destructive edit");});
test("JSON manifest parser",[](P){auto j=parse_json("{\"x\":\"\\u00f3\",\"n\":1}");require(j.at("x").str()=="ó","unicode");reject([]{parse_json("{\"x\":1,\"x\":2}");});});
test("Vocal gender male",[](P d){
    fixtures::ch_song(d/"ch");
    auto ini=d/"ch"/"song.ini";
    write(ini,read(ini)+"\nvocal_gender = male\n");
    require(inspect_input(d).vocal_gender==Opt("male"),"male");
});

test("Vocal gender female",[](P d){
    fixtures::ch_song(d/"ch");
    auto ini=d/"ch"/"song.ini";
    write(ini,read(ini)+"\nvocal_gender = female\n");
    require(inspect_input(d).vocal_gender==Opt("female"),"female");
});

test("Vocal gender case insensitive",[](P d){
    fixtures::ch_song(d/"ch");
    auto ini=d/"ch"/"song.ini";
    write(ini,read(ini)+"\nvocal_gender = Male\n");
    require(inspect_input(d).vocal_gender==Opt("male"),"case");
    write(ini,read(ini)+"\nvocal_gender = Female\n");
    require(inspect_input(d).vocal_gender==Opt("female"),"female case");
});

test("Vocal gender absent",[](P d){
    fixtures::ch_song(d/"ch");
    require(!inspect_input(d).vocal_gender,"absent");
});

test("Vocal gender invalid",[](P d){
    fixtures::ch_song(d/"ch");
    auto ini=d/"ch"/"song.ini";
    write(ini,read(ini)+"\nvocal_gender = invalid\n");
    require(!inspect_input(d).vocal_gender,"invalid");
});

test("DTA vocal gender replacement",[](P d){
    auto f=d/"songs.dta";
    S raw="(test ('name' \"Test\") ('vocal_gender' 'female'))";
    write(f,raw);
    set_vocal_gender(f,"male");
    require(read(f)=="(test ('name' \"Test\") ('vocal_gender' 'male'))","replacement");
    set_vocal_gender(f,"female");
    require(read(f)==raw,"reverse replacement");
});

test("DTA vocal gender insertion",[](P d){
    auto f=d/"songs.dta";
    write(f,"(test ('name' \"Test\"))");
    set_vocal_gender(f,"male");
    require(read(f).find("('vocal_gender' 'male')")!=S::npos,"insertion");
});

test("DTA vocal gender invalid rejection",[](P d){
    auto f=d/"songs.dta";
    S raw="(test ('vocal_gender' 'female'))";
    write(f,raw);
    reject([&]{set_vocal_gender(f,"invalid");});
    require(read(f)==raw,"original preserved");
});

test("SHA256",[](P d){write(d/"hash","abc");require(sha256(d/"hash")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","hash");});
test("full mocked CH/PS conversion",[&](P d){fixtures::ch_song(d/path("Música & Chart"));fixtures::legacy(d/"core");V args={"CH2GP4","convert",u8(d/path("Música & Chart")),u8(d/"GP4"),"--onyx",u8(mock),"--legacy",u8(d/"core"),"--mono",u8(mock),"--keep-work",u8(d/"debug")};require(entry(args)==0,"conversion");require(validate_gp4(d/"GP4").songs==V{"cu_zoiodelula"},"normalized output");require(nonempty(d/path("Música & Chart")/"notes.chart"),"original intact");require(entry(args)!=0,"existing output rejected");});
test("mocked prepared no Onyx",[&](P d){fixtures::rb(d/"songs");fixtures::legacy(d/"core");V args={"CH2GP4","convert",u8(d/"songs"),u8(d/"GP4"),"--legacy",u8(d/"core"),"--mono",u8(mock),"--shortname","custom"};require(entry(args)==0,"prepared conversion");require(validate_gp4(d/"GP4").songs==V{"cu_custom"},"custom shortname");});
test("CLI optional cu_ prefix",[&](P d){
    fixtures::rb(d/"songs");
    fixtures::legacy(d/"core");

    for(auto name:{"custom","cu_custom"}){
        auto out=d/path(name);
        V args={"CH2GP4","convert",
            u8(d/"songs"),u8(out),
            "--legacy",u8(d/"core"),
            "--mono",u8(mock),
            "--shortname",name};

        require(entry(args)==0,"conversion");
        require(validate_gp4(out).songs==V{"cu_custom"},
                "single cu_ prefix");
    }
});

auto reject_shortname=[&](P d,S name){
    fixtures::rb(d/"songs");
    fixtures::legacy(d/"core");

    V args={"CH2GP4","convert",
        u8(d/"songs"),u8(d/"GP4"),
        "--legacy",u8(d/"core"),
        "--mono",u8(mock),
        "--shortname",name};

    require(entry(args)!=0,"invalid shortname rejected");
    require(!path_exists(d/"GP4"),"no output published");
};

test("CLI rejects duplicate cu_ prefix",[&](P d){
    reject_shortname(d,"cu_cu_custom");
});

test("CLI rejects empty cu_ prefix",[&](P d){
    reject_shortname(d,"cu_");
});

test("CLI rejects prefixed reserved name",[&](P d){
    reject_shortname(d,"cu_con");
});

test("CLI rejects arbitrary underscores",[&](P d){
    reject_shortname(d,"custom_song");
});

test("CLI rejects uppercase shortname",[&](P d){
    reject_shortname(d,"cu_Custom");
});

test("CLI rejects oversized shortname",[&](P d){
    reject_shortname(d,"cu_abcdefghijklmnopqrstuvwxyz1");
});

// Exercise the real CLI pipeline with synthetic MIDI and the existing mock tools.
auto exercise_harm2=[&](P d,const S& input_midi,const S& expected,bool disabled){
    auto source=d/"song";
    fixtures::ch_song(source,"HARM2 test",true);
    write(source/"notes.mid",input_midi);
    fixtures::legacy(d/"core");
    V args={"CH2GP4","convert",u8(source),u8(d/"GP4"),
        "--onyx",u8(mock),"--legacy",u8(d/"core"),"--mono",u8(mock),
        "--keep-work",u8(d/"debug"),"--magma","require"};
    if(disabled)args.push_back("--no-repair-harm2");
    require(entry(args)==0,"mocked conversion");
    require(read(source/"notes.mid")==input_midi,"original MIDI untouched");
    size_t count=0;
    for(auto& e:fs::directory_iterator(d/"debug")){
        if(!e.is_directory())continue;
        ++count;
        require(read(e.path()/"source"/"notes.mid")==expected,"staged MIDI");
    }
    require(count==1,"one preserved working folder");
    require(validate_gp4(d/"GP4").songs==V{"cu_harm2test"},"valid GP4");
};
test("CLI repairs HARM2 only in staged source",[&](P d){
    exercise_harm2(d,midi_fixtures::repair_case(),midi_fixtures::expected_repair(),false);
});
test("CLI HARM2 repair opt-out",[&](P d){
    auto raw=midi_fixtures::repair_case();exercise_harm2(d,raw,raw,true);
});
test("CLI unsupported HARM2 remains unchanged",[&](P d){
    auto raw=midi_fixtures::smf({midi_fixtures::h1(),midi_fixtures::harmony("HARM2",450,500)});
    exercise_harm2(d,raw,raw,false);
});
// The portable INI defaults are applied by the real CLI; explicit switches
// retain precedence and a malformed file must not publish an output.
test("CLI config controls staged MIDI, Magma mode and work directory",[&](P d){
    auto source=d/"song";fixtures::ch_song(source,"Settings test",true);
    auto raw=midi_fixtures::repair_case();write(source/"notes.mid",raw);
    fixtures::legacy(d/"core");
    auto ini=d/"CH2GP4.ini";write(ini,"[Conversion]\nRepairHARM2=false\nMagmaMode=require\nKeepWork=true\n[Paths]\nWorkDirectory=logs\n");
    V args={"CH2GP4","convert",u8(source),u8(d/"out"),"--onyx",u8(mock),"--legacy",u8(d/"core"),"--mono",u8(mock),"--config",u8(ini)};
    require(entry(args)==0,"config conversion");
    size_t n=0;for(auto& e:fs::directory_iterator(d/"logs"))if(e.is_directory()){
        ++n;require(read(e.path()/"source"/"notes.mid")==raw,"INI disables repair");
        require(read(e.path()/"onyx-project"/"song.yml").find("magma: require")!=S::npos,"INI magma mode");
    }require(n==1,"INI work location");
    args[3]=u8(d/"out2");args.insert(args.end(),{"--repair-harm2","--magma","try","--keep-work",u8(d/"override")});
    require(entry(args)==0,"explicit override");
    n=0;for(auto& e:fs::directory_iterator(d/"override"))if(e.is_directory()){
        ++n;require(read(e.path()/"source"/"notes.mid")==midi_fixtures::expected_repair(),"explicit repair");
        require(read(e.path()/"onyx-project"/"song.yml").find("magma: try")!=S::npos,"explicit magma");
    }require(n==1&&read(source/"notes.mid")==raw,"explicit work and original intact");
});
test("CLI explicit no-keep-work overrides config",[&](P d){
    fixtures::ch_song(d/"song");fixtures::legacy(d/"core");
    auto ini=d/"CH2GP4.ini";write(ini,"[Conversion]\nKeepWork=true\n[Paths]\nWorkDirectory=logs\n");
    V args={"CH2GP4","convert",u8(d/"song"),u8(d/"out"),"--onyx",u8(mock),"--legacy",u8(d/"core"),"--mono",u8(mock),"--config",u8(ini),"--no-keep-work"};
    require(entry(args)==0&&!path_exists(d/"logs"),"no kept files");
});
test("CLI rejects malformed config and conflicting options",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");
    auto ini=d/"bad.ini";write(ini,"[Conversion]\nMagmaMode=invalid\n");
    V base={"CH2GP4","convert",u8(d/"songs"),u8(d/"out"),"--legacy",u8(d/"core"),"--mono",u8(mock)};
    auto args=base;args.insert(args.end(),{"--config",u8(ini)});require(entry(args)!=0&&!path_exists(d/"out"),"bad INI");
    args=base;args.insert(args.end(),{"--config",u8(ini),"--no-config"});require(entry(args)!=0,"conflicting config");
    args=base;args.insert(args.end(),{"--repair-harm2","--no-repair-harm2"});require(entry(args)!=0,"conflicting repair");
    args=base;args.insert(args.end(),{"--keep-work",u8(d/"work"),"--no-keep-work"});require(entry(args)!=0&&!path_exists(d/"work"),"conflicting keep");
});
test("conversion fails before publish",[&](P d){fixtures::ch_song(d/"song");fixtures::legacy(d/"core");V args={"CH2GP4","convert",u8(d/"song"),u8(d/"GP4"),"--legacy",u8(d/"core"),"--onyx",u8(d/"nonexistent")};require(entry(args)!=0&&!path_exists(d/"GP4"),"no output");});
test("PKG-only conversion stages and publishes file",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");auto out=d/"song.pkg";
    V args={"CH2PS4","convert",u8(d/"songs"),u8(out),"--legacy",u8(d/"core"),"--mono",u8(mock),"--format","pkg","--no-config"};
    require(entry(args,mock)==0&&fs::is_regular_file(out),"PKG output");signature(out,S("\x7f""CNT",4));
    auto before=read(out);require(entry(args,mock)!=0&&read(out)==before,"existing package preserved");
    require(entry({"CH2PS4","validate-pkg",u8(out)},mock)==0,"mock validation");
});
test("GP4 + PKG atomic output folder",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");auto out=d/"both";
    V args={"CH2PS4","convert",u8(d/"songs"),u8(out),"--legacy",u8(d/"core"),"--mono",u8(mock),"--format","both","--no-config"};
    require(entry(args,mock)==0,"both conversion");auto g=validate_gp4(out/"gp4");
    signature(out/path(g.cid+".pkg"),S("\x7f""CNT",4));
});
test("PKG conversion failure publishes neither format",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");
    V args={"CH2PS4","convert",u8(d/"songs"),u8(d/"both"),"--legacy",u8(d/"core"),"--mono",u8(mock),"--format","both","--shortname","badpkg","--no-config"};
    require(entry(args,mock)!=0&&!path_exists(d/"both"),"failed package no publication");
    args[3]=u8(d/"invalid");args[11]="invalidpkg"; // explicit shortname
    require(entry(args,mock)!=0&&!path_exists(d/"invalid"),"invalid signature no publication");
});
test("standalone pack and source preserved",[&](P d){
    fixtures::gp4(d/"gp4","test");auto before=read(d/"gp4"/"project.gp4");
    require(entry({"CH2PS4","pack",u8(d/"gp4"),u8(d/"song.pkg")},mock)==0,"pack");
    require(read(d/"gp4"/"project.gp4")==before,"GP4 unchanged");
    require(entry({"CH2PS4","pack",u8(d/"gp4"),u8(d/"gp4"/"song.pkg")},mock)!=0,"nested output rejected");
});
test("format INI and explicit CLI override",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");auto ini=d/"config.ini";
    write(ini,"[Conversion]\nOutputFormat=pkg\n");
    V args={"CH2PS4","convert",u8(d/"songs"),u8(d/"song.pkg"),"--legacy",u8(d/"core"),"--mono",u8(mock),"--config",u8(ini)};
    require(entry(args,mock)==0,"INI package output");
    args[3]=u8(d/"gp4");args.insert(args.end(),{"--format","gp4"});
    require(entry(args,mock)==0&&fs::is_directory(d/"gp4"),"CLI overrides INI");
});
test("invalid format and extension fail before conversion",[&](P d){
    fixtures::rb(d/"songs");fixtures::legacy(d/"core");
    V args={"CH2PS4","convert",u8(d/"songs"),u8(d/"output"),"--legacy",u8(d/"core"),"--mono",u8(mock),"--format","invalid","--no-config"};
    require(entry(args,mock)!=0&&!path_exists(d/"output"),"invalid mode");
    args[9]="pkg";require(entry(args,mock)!=0&&!path_exists(d/"output"),"extension required");
});
std::cout<<pass<<" passed, "<<errors<<" failed\n";return errors?1:0;}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){console_init();V a;for(int i=0;i<argc;++i)a.push_back(u8(P(argv[i])));return suite(a);}
#else
int main(int argc,char** argv){console_init();return suite(V(argv,argv+argc));}
#endif
