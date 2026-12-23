#include "fixtures.hpp"
using namespace ch;
static int go(const V& a){try{if(a.size()<2)fail("Mock arguments missing");const auto& op=a[1];if(op=="pack"&&a.size()==5){
    auto g=validate_gp4(path(a[2]));if(g.cid!=a[4])fail("Mock content ID mismatch");
    if(g.songs==V{"cu_badpkg"})fail("Mock package build failure");
    write(path(a[3]),g.songs==V{"cu_invalidpkg"}?"invalid":S("\x7f""CNT synthetic",14));
}else if(op=="validate"&&a.size()==3){signature(path(a[2]),S("\x7f""CNT",4));}
else if(op=="import"){auto project=path(a.back());fs::create_directories(project);write(project/"song.yml","metadata: {}\ntargets: {}\n");}else if(op=="build"){auto yaml=read(path(a[2]));if(yaml.find("game: rb3")==S::npos||yaml.find("magma:")==S::npos)fail("Target missing");write(path(a.back()),"CON synthetic");}else if(op=="extract"){fixtures::rb(path(a.back())/"songs");}else if(a.size()==5){auto in=path(a[2]);auto i=inspect_input(in);if(i.songs.size()!=1)fail("Mock core expects one song");auto name = i.songs[0];
if(!name.starts_with("cu_"))
    name = "cu_" + name;
fixtures::gp4(path(a[3]),name);}else fail("Unknown mock invocation");return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){console_init();V a;for(int i=0;i<argc;++i)a.push_back(u8(P(argv[i])));return go(a);}
#else
int main(int argc,char** argv){console_init();return go(V(argv,argv+argc));}
#endif
