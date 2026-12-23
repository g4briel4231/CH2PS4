#include "common.hpp"
#include "settings.hpp"
#include <cstdlib>
#include <clocale>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#include <cerrno>
#endif
namespace ch {
void console_init(){std::setlocale(LC_ALL,"");
#ifdef _WIN32
 SetConsoleOutputCP(CP_UTF8);SetConsoleCP(CP_UTF8);
#endif
}
P executable_location(){
#ifdef _WIN32
 std::wstring buf(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,buf.data(),static_cast<DWORD>(buf.size()));if(!n||n>=buf.size())fail("Cannot locate executable");buf.resize(n);return P(buf);
#else
 return fs::read_symlink("/proc/self/exe");
#endif
}
P home(){
#ifdef _WIN32
 if(auto p=_wgetenv(L"USERPROFILE"))return P(p);
#else
 if(auto p=std::getenv("HOME"))return P(p);
#endif
 return fs::current_path();
}
std::optional<P> find_exe(const S& s){P p=path(s);auto valid=[](const P& x){if(!fs::is_regular_file(x))return false;
#ifdef _WIN32
 return true;
#else
 return access(x.c_str(),X_OK)==0;
#endif
 };if(valid(p))return canonical_abs(p);
 if(p.has_parent_path())return std::nullopt;
#ifdef _WIN32
 std::wstring w=p.wstring();if(!p.has_extension())w+=L".exe";std::wstring out(32768,L'\0');DWORD n=SearchPathW(nullptr,w.c_str(),nullptr,static_cast<DWORD>(out.size()),out.data(),nullptr);if(n&&n<out.size()){out.resize(n);return canonical_abs(P(out));}
#else
 if(auto env=std::getenv("PATH"))for(auto& dir:split(env,':')){P e=path(dir.empty()?".":dir)/p;if(valid(e))return canonical_abs(e);}
#endif
 return std::nullopt;}
P require_exe(const S& s){auto p=find_exe(s);if(!p)fail("Executable not found: "+s);return *p;}
#ifdef _WIN32
namespace {
struct OwnedHandle {
    HANDLE h=nullptr;
    OwnedHandle()=default;
    OwnedHandle(const OwnedHandle&)=delete;
    OwnedHandle& operator=(const OwnedHandle&)=delete;
    ~OwnedHandle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
void inheritable_std(OwnedHandle& dst,DWORD which,DWORD access) {
    auto h=GetStdHandle(which);
    if(h&&h!=INVALID_HANDLE_VALUE&&
       DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&dst.h,0,TRUE,DUPLICATE_SAME_ACCESS))
        return;
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    dst.h=CreateFileW(L"NUL",access,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    if(dst.h==INVALID_HANDLE_VALUE)fail("Cannot create a standard stream for backend");
}
bool redirected(DWORD which) {
    auto h=GetStdHandle(which);
    if(!h||h==INVALID_HANDLE_VALUE)return false;
    auto type=GetFileType(h);
    return type==FILE_TYPE_PIPE||type==FILE_TYPE_DISK;
}
}
#endif
void run(const std::vector<P>& args,const P& cwd){if(args.empty())fail("Empty command");std::cout<<">";for(auto& a:args)std::cout<<" "<<q(u8(a));std::cout<<std::endl;
#ifdef _WIN32
 std::wstring cmd;for(auto& a:args){if(!cmd.empty())cmd+=L' ';cmd+=quote_windows_arg(a.wstring());}
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 // GUI starts the CLI with redirected stdout/stderr and no console.
 // Explicitly forward those streams to the conversion backends.
 OwnedHandle in,out,err;BOOL inherit=FALSE;DWORD flags=0;
 if(redirected(STD_OUTPUT_HANDLE)||redirected(STD_ERROR_HANDLE)){
    inheritable_std(in,STD_INPUT_HANDLE,GENERIC_READ);
    inheritable_std(out,STD_OUTPUT_HANDLE,GENERIC_WRITE);
    inheritable_std(err,STD_ERROR_HANDLE,GENERIC_WRITE);
    si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in.h;si.hStdOutput=out.h;si.hStdError=err.h;
    inherit=TRUE;if(!GetConsoleWindow())flags=CREATE_NO_WINDOW;
 }
 if(!CreateProcessW(args[0].c_str(),cmd.data(),nullptr,nullptr,inherit,flags,nullptr,cwd.c_str(),&si,&pi))
    fail("External process failed to start (Windows error "+std::to_string(GetLastError())+")");
 CloseHandle(pi.hThread);OwnedHandle process;process.h=pi.hProcess;
 DWORD wait=WaitForSingleObject(process.h,INFINITE),code=1;
 if(wait!=WAIT_OBJECT_0||!GetExitCodeProcess(process.h,&code))fail("Cannot wait for external process");
 if(code)fail("External command failed (exit "+std::to_string(code)+"): "+u8(args[0]));
#else
 std::vector<S> ss;for(auto& a:args)ss.push_back(a.string());std::vector<char*> argv;for(auto& s:ss)argv.push_back(s.data());argv.push_back(nullptr);auto pid=fork();if(pid<0)fail("fork failed");if(pid==0){if(chdir(cwd.c_str())!=0)_exit(126);execv(argv[0],argv.data());_exit(127);}int status;while(waitpid(pid,&status,0)<0){if(errno!=EINTR)fail("waitpid failed");}if(!WIFEXITED(status)||WEXITSTATUS(status)!=0)fail("External command failed: "+u8(args[0]));
#endif
}
}
