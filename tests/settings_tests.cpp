#include "settings.hpp"
using namespace ch;
static void require(bool yes,const char* reason){if(!yes)fail(reason);}
static void reject(auto f){try{f();}catch(const std::exception&){return;}fail("Expected error");}
int main(){
    Temp w;int passed=0,failed=0;
    auto test=[&](const char* n,auto f){
        try{Temp t(w.dir);f(t.dir);std::cout<<"PASS "<<n<<'\n';++passed;}
        catch(const std::exception& e){std::cerr<<"FAIL "<<n<<": "<<e.what()<<'\n';++failed;}
    };
    test("missing INI defaults",[](P d){
        auto p=d/"CH2PS4.ini";auto s=load_settings(p);
        require(s.repair_harm2&&!s.keep_work&&s.magma_mode=="try"&&!path_exists(p),"defaults");
    });
    test("UTF-8 BOM and case insensitive keys",[](P d){
        auto p=d/"CH2PS4.ini";write(p,"\xef\xbb\xbf[CONVERSION]\r\nRepairHARM2=FALSE\r\nMagmaMode=Require\r\nKeepWork=1\r\n[Paths]\nOutputDirectory=Música & Chart=a\n");
        auto s=load_settings(p);require(!s.repair_harm2&&s.keep_work&&s.magma_mode=="require"&&s.output_directory=="Música & Chart=a","parse");
    });
    test("save and load Unicode paths",[](P d){
        auto p=d/"CH2PS4.ini";Settings s;s.repair_harm2=false;s.magma_mode="require";s.keep_work=true;
        s.work_directory="Depuração";s.output_directory="Música & Charts";s.last_input_directory="Entrada";
        save_settings(p,s);auto r=load_settings(p);
        require(!r.repair_harm2&&r.keep_work&&r.magma_mode=="require"&&r.output_directory==s.output_directory&&r.work_directory==s.work_directory&&r.last_input_directory==s.last_input_directory,"roundtrip");
    });
    test("unknown keys preserved on settings update",[](P d){
        auto p=d/"CH2PS4.ini";write(p,"[future]\noption=hello=1\n[Conversion]\nRepairHARM2=true\n");
        auto s=load_settings(p);s.repair_harm2=false;save_settings(p,s);
        require(read(p).find("option=hello=1")!=S::npos&&!load_settings(p).repair_harm2,"save");
    });
    test("malformed existing config untouched",[](P d){
        auto p=d/"CH2PS4.ini";S bad="[Conversion]\nKeepWork=maybe\n";write(p,bad);
        reject([&]{load_settings(p);});reject([&]{save_settings(p,Settings{});});
        require(read(p)==bad,"no destructive save");
    });
    test("duplicate keys rejected",[](P d){
        auto p=d/"CH2PS4.ini";write(p,"[Conversion]\nKeepWork=true\nkeepwork=false\n");reject([&]{load_settings(p);});
    });
    test("invalid mode and syntax rejected",[](P d){
        auto p=d/"CH2PS4.ini";write(p,"[Conversion]\nMagmaMode=skip\n");reject([&]{load_settings(p);});
        write(p,"[Conversion\nKeepWork=true\n");reject([&]{load_settings(p);});
    });
    test("embedded NUL rejected",[](P d){
        auto p=d/"CH2PS4.ini";write(p,S("[Conversion]\nKeepWork=tr\0ue\n",29));reject([&]{load_settings(p);});
    });
    test("relative and default work paths",[](P d){
        auto p=d/"CH2PS4.ini";Settings s;s.keep_work=true;
        require(configured_work_directory(p,s)==canonical_abs(d/"work"),"default work");
        s.work_directory="Logs";
        require(resolve_preferences(s,p).keep_work==std::optional<P>(canonical_abs(d/"Logs")),"relative work");
    });
    test("CLI explicit preferences override INI",[](P d){
        Settings s;s.repair_harm2=false;s.magma_mode="require";s.keep_work=true;
        auto r=resolve_preferences(s,d/"CH2PS4.ini",true,"try",{},true);
        require(r.repair_harm2&&r.magma_mode=="try"&&!r.keep_work,"override");
        auto w=resolve_preferences(s,d/"CH2PS4.ini",{}, {}, d/"explicit");
        require(w.keep_work==std::optional<P>(canonical_abs(d/"explicit")),"explicit work");
        reject([&]{resolve_preferences(s,d/"CH2PS4.ini",{}, {}, d/"explicit",true);});
    });
    test("GUI arguments explicit, Unicode and spaces",[](P d){
        Settings s;s.repair_harm2=false;s.keep_work=true;s.magma_mode="require";
        auto a=gui_convert_args(d/path("Música & Chart.zip"),d/"GP4 Test","cu_example",s,d/"CH2PS4.ini");
        require(a==V{"convert",u8(canonical_abs(d/path("Música & Chart.zip"))),u8(canonical_abs(d/"GP4 Test")),"--no-config","--no-repair-harm2","--magma","require","--format","gp4","--shortname","cu_example","--keep-work",u8(canonical_abs(d/"work"))},"args");
        reject([&]{gui_convert_args(d/"in",d/"out","Bad_Name",s,d/"CH2PS4.ini");});
    });
    test("GUI default arguments disable inherited keep work",[](P d){
        auto a=gui_convert_args(d/"in",d/"out","",Settings{},d/"CH2PS4.ini");
        require(a.back()=="--no-keep-work"&&std::find(a.begin(),a.end(),"--shortname")==a.end(),"defaults");
    });
    test("forget last input when requested",[](P d){
        Settings s;s.remember_last_directory=false;s.last_input_directory="private";
        auto p=d/"CH2PS4.ini";save_settings(p,s);require(load_settings(p).last_input_directory.empty(),"forgotten");
    });
    test("output format saved and strict",[](P d){
        Settings s;s.output_format="both";auto ini=d/"CH2PS4.ini";
        save_settings(ini,s);require(load_settings(ini).output_format=="both","roundtrip");
        auto args=gui_convert_args(d/"in",d/"out","",s,ini);
        auto i=std::find(args.begin(),args.end(),"--format");
        require(i!=args.end()&&i+1!=args.end()&&*(i+1)=="both","GUI passes selected format");
        write(ini,"[Conversion]\nOutputFormat=unknown\n");reject([&]{load_settings(ini);});
    });
    test("Windows command line quoting",[](P){
        require(quote_windows_arg(L"")==L"\"\"","empty");
        require(quote_windows_arg(L"A & B")==L"\"A & B\"","spaces");
        require(quote_windows_arg(L"C:\\folder\\")==L"\"C:\\folder\\\\\"","trailing slash");
        require(quote_windows_arg(L"a\"b")==L"\"a\\\"b\"","embedded quote");
    });
    std::cout<<passed<<" passed, "<<failed<<" failed\n";return failed?1:0;
}
