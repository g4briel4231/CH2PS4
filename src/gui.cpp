// CH2PS4 native Windows GUI. The tested conversion pipeline runs in the
// sibling CH2PS4.exe; the UI does not duplicate the backend.
#include "settings.hpp"
#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <objbase.h>
#include <utility>
#include <climits>
#include <cwchar>
#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {
using namespace ch;
constexpr UINT_PTR process_timer=1;
constexpr int log_cap=320000;
constexpr std::size_t line_cap=65536;
enum : int {
    ID_INPUT=100,ID_FOLDER,ID_ZIP,ID_OUTPUT,ID_DEST,ID_SHORTNAME,
    ID_REPAIR,ID_KEEP,ID_MAGMA,ID_INSPECT,ID_CONVERT,ID_OPEN,ID_LOG,ID_FORMAT,ID_CLEAR,ID_CANCEL,
    ID_EXIT=200,ID_DOCTOR,ID_VALIDATE,ID_VALIDATE_PKG,ID_SAVE,ID_EDIT_INI,ID_RELOAD,ID_ABOUT
};
std::wstring wide(const S& s) {
    if(s.empty())return {};
    if(s.size()>INT_MAX)return L"[Text too long]";
    int n=static_cast<int>(s.size());
    UINT page=CP_UTF8;DWORD flags=MB_ERR_INVALID_CHARS;
    int len=MultiByteToWideChar(page,flags,s.data(),n,nullptr,0);
    if(!len){page=CP_ACP;flags=0;len=MultiByteToWideChar(page,flags,s.data(),n,nullptr,0);}
    if(!len)return L"[Text decoding error]";
    std::wstring r(static_cast<size_t>(len),L'\0');
    MultiByteToWideChar(page,flags,s.data(),n,r.data(),len);return r;
}
S narrow(const std::wstring& w) {
    if(w.empty())return {};
    if(w.size()>INT_MAX)fail("Text is too long");
    int n=static_cast<int>(w.size());
    int len=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),n,nullptr,0,nullptr,nullptr);
    if(!len)fail("Invalid Unicode text");
    S r(static_cast<size_t>(len),'\0');
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),n,r.data(),len,nullptr,nullptr))fail("Cannot encode Unicode text");
    return r;
}
struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    ~Handle(){reset();}
    void reset(HANDLE next=nullptr){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=next;}
    HANDLE release(){return std::exchange(h,nullptr);}
    bool valid()const{return h&&h!=INVALID_HANDLE_VALUE;}
};
template<typename T> struct ComPtr {
    T* p=nullptr;
    ComPtr()=default;ComPtr(const ComPtr&)=delete;ComPtr& operator=(const ComPtr&)=delete;
    ~ComPtr(){if(p)p->Release();}
};
std::optional<P> pick_path(HWND owner,bool folder,const P& initial,const wchar_t* title,const wchar_t* filter=L"*.zip") {
    ComPtr<IFileOpenDialog> dlg;
    HRESULT hr=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dlg.p));
    if(FAILED(hr))fail("Cannot open the Windows file picker");
    FILEOPENDIALOGOPTIONS flags=0;
    if(FAILED(dlg.p->GetOptions(&flags)))fail("Cannot configure file picker");
    if(FAILED(dlg.p->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|(folder?FOS_PICKFOLDERS:FOS_FILEMUSTEXIST))))
        fail("Cannot configure file picker");
    dlg.p->SetTitle(title);
    if(!folder){
        const COMDLG_FILTERSPEC types[]={{wcscmp(filter,L"*.pkg")==0?L"PS4 package (*.pkg)":L"Chart ZIP (*.zip)",filter}};
        dlg.p->SetFileTypes(1,types);dlg.p->SetFileTypeIndex(1);
    }
    if(!initial.empty()&&fs::is_directory(initial)){
        ComPtr<IShellItem> start;
        if(SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(),nullptr,IID_PPV_ARGS(&start.p))))
            dlg.p->SetFolder(start.p);
    }
    hr=dlg.p->Show(owner);
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return std::nullopt;
    if(FAILED(hr))fail("Windows file picker failed");
    ComPtr<IShellItem> item;
    if(FAILED(dlg.p->GetResult(&item.p)))fail("No file picker result");
    PWSTR name=nullptr;
    if(FAILED(item.p->GetDisplayName(SIGDN_FILESYSPATH,&name))||!name)fail("Could not get the selected path");
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> owned(name,CoTaskMemFree);
    return P(owned.get());
}
std::wstring get_text(HWND ctrl) {
    auto len=GetWindowTextLengthW(ctrl);
    std::wstring text(static_cast<size_t>(len)+1,L'\0');
    auto actual=GetWindowTextW(ctrl,text.data(),len+1);
    text.resize(static_cast<size_t>(actual));return text;
}
bool checked(HWND ctrl){return SendMessageW(ctrl,BM_GETCHECK,0,0)==BST_CHECKED;}
void set_check(HWND ctrl,bool value){SendMessageW(ctrl,BM_SETCHECK,value?BST_CHECKED:BST_UNCHECKED,0);}
bool supported_input(const P& p){return fs::is_directory(p)||(fs::is_regular_file(p)&&lower(u8(p.extension()))==".zip");}
P suggested_output(const P& input,const P& parent,const S& format) {
    auto name=input.empty()?P(L"Converted"):input.filename();
    if(name.empty())name=input.parent_path().filename();
    if(lower(u8(name.extension()))==".zip")name=name.stem();
    if(name.empty())name=L"Converted";
    auto text=name.wstring()+(format=="pkg"?L".pkg":format=="both"?L"_PS4":L"_GP4");
    return parent/P(text);
}

struct App {
    HWND hwnd=nullptr,input=nullptr,output=nullptr,shortname=nullptr,repair=nullptr,keep=nullptr,magma=nullptr;
    HWND input_label=nullptr,output_label=nullptr,short_label=nullptr,options=nullptr,format_label=nullptr,format_box=nullptr;
    HWND folder_btn=nullptr,zip_btn=nullptr,dest_btn=nullptr,inspect_btn=nullptr,convert_btn=nullptr,open_btn=nullptr;
    HWND log_label=nullptr,log=nullptr,progress=nullptr,status=nullptr,clear_btn=nullptr,cancel_btn=nullptr;
    HFONT font=nullptr,log_font=nullptr;
    HMENU menu=nullptr;
    int dpi=96;
    Settings prefs;
    P config_file,cli,last_output,current_output,last_suggestion;
    Handle process,pipe,job;
    bool cancel_requested=false;
    S pending;
    S task;
    ~App(){if(font)DeleteObject(font);if(log_font)DeleteObject(log_font);}
    bool busy()const{return process.valid();}
    int px(int v)const{return MulDiv(v,dpi,96);}
    HWND control(const wchar_t* cls,const wchar_t* title,DWORD style,int id=0,DWORD ex=0) {
        auto child=CreateWindowExW(ex,cls,title,WS_CHILD|WS_VISIBLE|style,0,0,1,1,hwnd,
                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!child)fail("Cannot create a GUI control");
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        return child;
    }
    void append(std::wstring_view text) {
        // Retain only a bounded UI log; the child stream is still drained.
        std::wstring s;
        s.reserve(text.size()+16);
        for(size_t i=0;i<text.size();++i) {
            if(text[i]==L'\n'&&(i==0||text[i-1]!=L'\r'))s+=L'\r';
            if(text[i]!=L'\0')s+=text[i];
        }
        if(s.size()>static_cast<size_t>(log_cap/2))s.erase(0,s.size()-log_cap/2);
        SendMessageW(log,EM_SETREADONLY,FALSE,0);
        auto len=GetWindowTextLengthW(log);
        if(len+static_cast<int>(s.size())>log_cap){
            SendMessageW(log,EM_SETSEL,0,len/2);
            SendMessageW(log,EM_REPLACESEL,FALSE,reinterpret_cast<LPARAM>(L""));
            len=GetWindowTextLengthW(log);
        }
        SendMessageW(log,EM_SETSEL,len,len);
        SendMessageW(log,EM_REPLACESEL,FALSE,reinterpret_cast<LPARAM>(s.c_str()));
        SendMessageW(log,EM_SETREADONLY,TRUE,0);
        SendMessageW(log,EM_SCROLLCARET,0,0);
    }
    void say(const S& s){append(wide(s));}
    void set_status(const wchar_t* s){SetWindowTextW(status,s);}
    void error(const S& s) {
        if(log)say("Error: "+s+"\n");
        if(status)set_status(L"Error");
        MessageBoxW(hwnd,wide(s).c_str(),L"CH2PS4",MB_OK|MB_ICONERROR);
    }
    void make_menu() {
        menu=CreateMenu();
        auto file=CreatePopupMenu(),tools=CreatePopupMenu(),settings=CreatePopupMenu(),help=CreatePopupMenu();
        AppendMenuW(file,MF_STRING,ID_FOLDER,L"Open chart &folder...");
        AppendMenuW(file,MF_STRING,ID_ZIP,L"Open chart &ZIP...");
        AppendMenuW(file,MF_SEPARATOR,0,nullptr);AppendMenuW(file,MF_STRING,ID_EXIT,L"E&xit");
        AppendMenuW(tools,MF_STRING,ID_DOCTOR,L"&Doctor");
        AppendMenuW(tools,MF_STRING,ID_VALIDATE,L"&Validate GP4 folder...");
        AppendMenuW(tools,MF_STRING,ID_VALIDATE_PKG,L"Validate &PKG file...");
        AppendMenuW(settings,MF_STRING,ID_SAVE,L"&Save current settings");
        AppendMenuW(settings,MF_STRING,ID_EDIT_INI,L"&Open CH2PS4.ini");
        AppendMenuW(settings,MF_STRING,ID_RELOAD,L"&Reload settings");
        AppendMenuW(help,MF_STRING,ID_ABOUT,L"&About");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"&File");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(tools),L"&Tools");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(settings),L"&Settings");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(help),L"&Help");
        SetMenu(hwnd,menu);
    }
    void create() {
        auto dc=GetDC(hwnd);if(dc){dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(hwnd,dc);}
        font=CreateFontW(-MulDiv(9,dpi,72),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        log_font=CreateFontW(-MulDiv(9,dpi,72),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH,L"Consolas");
        make_menu();
        input_label=control(L"STATIC",L"Input chart (folder or ZIP)",0);
        input=control(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,ID_INPUT,WS_EX_CLIENTEDGE);
        folder_btn=control(L"BUTTON",L"Folder...",WS_TABSTOP|BS_PUSHBUTTON,ID_FOLDER);
        zip_btn=control(L"BUTTON",L"ZIP...",WS_TABSTOP|BS_PUSHBUTTON,ID_ZIP);
        output_label=control(L"STATIC",L"Output project (new folder)",0);
        output=control(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,ID_OUTPUT,WS_EX_CLIENTEDGE);
        dest_btn=control(L"BUTTON",L"Browse...",WS_TABSTOP|BS_PUSHBUTTON,ID_DEST);
        short_label=control(L"STATIC",L"Shortname (optional)",0);
        shortname=control(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,ID_SHORTNAME,WS_EX_CLIENTEDGE);
        SendMessageW(shortname,EM_SETLIMITTEXT,29,0);
        SendMessageW(shortname,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Automatic"));
        format_label=control(L"STATIC",L"Output format",0);
        format_box=control(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,ID_FORMAT);
        for(auto label:{L"GP4 project",L"PS4 PKG (experimental)",L"GP4 + PKG (experimental)"})
            SendMessageW(format_box,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
        options=control(L"BUTTON",L"Conversion options",BS_GROUPBOX);
        repair=control(L"BUTTON",L"Repair missing HARM2 phrases",WS_TABSTOP|BS_AUTOCHECKBOX,ID_REPAIR);
        keep=control(L"BUTTON",L"Keep intermediate files",WS_TABSTOP|BS_AUTOCHECKBOX,ID_KEEP);
        magma=control(L"BUTTON",L"Require successful Magma compilation",WS_TABSTOP|BS_AUTOCHECKBOX,ID_MAGMA);
        inspect_btn=control(L"BUTTON",L"Inspect",WS_TABSTOP|BS_PUSHBUTTON,ID_INSPECT);
        convert_btn=control(L"BUTTON",L"Convert to GP4",WS_TABSTOP|BS_DEFPUSHBUTTON,ID_CONVERT);
        open_btn=control(L"BUTTON",L"Open output",WS_TABSTOP|BS_PUSHBUTTON,ID_OPEN);
        cancel_btn=control(L"BUTTON",L"Cancel",WS_TABSTOP|BS_PUSHBUTTON,ID_CANCEL);
        log_label=control(L"STATIC",L"Conversion log",0);
        clear_btn=control(L"BUTTON",L"Clear log",WS_TABSTOP|BS_PUSHBUTTON,ID_CLEAR);
        log=control(L"EDIT",L"",WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,ID_LOG,WS_EX_CLIENTEDGE);
        if(log_font)SendMessageW(log,WM_SETFONT,reinterpret_cast<WPARAM>(log_font),TRUE);
        SendMessageW(log,EM_SETLIMITTEXT,log_cap,0);
        progress=control(PROGRESS_CLASSW,L"",PBS_SMOOTH);
        SendMessageW(progress,PBM_SETRANGE32,0,100);
        status=control(L"STATIC",L"Ready",SS_NOPREFIX);
        DragAcceptFiles(hwnd,TRUE);
        config_file=settings_path();cli=config_file.parent_path()/L"CH2PS4.exe";
        say("CH2PS4 "+S(version)+"\nNative Windows GUI\n");
        try {
            prefs=load_settings(config_file);
            if(!path_exists(config_file))save_settings(config_file,prefs);
        } catch(const std::exception& e){say("Settings warning: "+S(e.what())+"\nUsing defaults until settings are reloaded.\n");}
        apply_options();
        if(!nonempty(cli))say("CH2PS4.exe is missing beside the GUI.\n");
        else say("Ready. Select a chart folder or ZIP.\n");
        update_enabled();layout();
    }
    void move(HWND h,int x,int y,int w,int height) {
        if(h)MoveWindow(h,px(x),px(y),px(std::max(w,1)),px(std::max(height,1)),TRUE);
    }
    void layout() {
        RECT r{};GetClientRect(hwnd,&r);
        int w=MulDiv(r.right,96,dpi),h=MulDiv(r.bottom,96,dpi),full=w-28;
        move(input_label,14,12,full,18);
        move(input,14,34,full-166,27);move(folder_btn,w-176,34,80,27);move(zip_btn,w-90,34,76,27);
        move(output_label,14,70,full,18);
        move(output,14,91,full-92,27);move(dest_btn,w-102,91,88,27);
        move(short_label,14,132,144,23);move(shortname,160,129,full-146,27);
        move(format_label,14,169,144,23);move(format_box,160,165,full-146,150);
        move(options,14,202,full,109);
        move(repair,27,222,full-28,23);move(keep,27,249,full-28,23);move(magma,27,276,full-28,23);
        move(inspect_btn,14,322,100,31);move(convert_btn,122,322,170,31);move(open_btn,300,322,112,31);move(cancel_btn,420,322,100,31);
        move(log_label,14,364,full-100,19);move(clear_btn,w-104,359,90,26);move(log,14,387,full,h-457);
        move(progress,14,h-59,full,13);move(status,14,h-33,full,20);
    }
    void update_enabled() {
        auto active=!busy();
        for(HWND c:{input,output,shortname,folder_btn,zip_btn,dest_btn,repair,keep,magma,format_box,inspect_btn,convert_btn,clear_btn})
            EnableWindow(c,active);
        EnableWindow(open_btn,active&&!last_output.empty());
        EnableWindow(cancel_btn,!active&&!cancel_requested);
        for(int id:{ID_FOLDER,ID_ZIP,ID_DOCTOR,ID_VALIDATE,ID_VALIDATE_PKG,ID_SAVE,ID_EDIT_INI,ID_RELOAD})
            EnableMenuItem(menu,id,MF_BYCOMMAND|(active?MF_ENABLED:MF_GRAYED));
        DrawMenuBar(hwnd);
    }
    S selected_format() const {
        auto idx=SendMessageW(format_box,CB_GETCURSEL,0,0);
        return idx==1?"pkg":idx==2?"both":"gp4";
    }
    void format_changed() {
        auto f=selected_format();
        SetWindowTextW(output_label,f=="pkg"?L"Output package (new .pkg file)":L"Output project (new folder)");
        SetWindowTextW(convert_btn,f=="gp4"?L"Convert to GP4":f=="pkg"?L"Convert to PKG":L"Convert to GP4 + PKG");
        auto existing=get_text(output),i=get_text(input);
        if(!i.empty()&&(existing.empty()||(!last_suggestion.empty()&&P(existing)==last_suggestion))){
            auto in=canonical_abs(P(i));
            auto parent=existing.empty()?settings_directory(config_file,prefs.output_directory):canonical_abs(P(existing)).parent_path();
            if(parent.empty()||!fs::is_directory(parent))parent=in.parent_path();
            last_suggestion=suggested_output(in,parent,f);SetWindowTextW(output,last_suggestion.c_str());
        }
    }
    void apply_options() {
        set_check(repair,prefs.repair_harm2);set_check(keep,prefs.keep_work);set_check(magma,prefs.magma_mode=="require");
        SendMessageW(format_box,CB_SETCURSEL,prefs.output_format=="pkg"?1:prefs.output_format=="both"?2:0,0);format_changed();
    }
    Settings current_options() {
        auto s=prefs;
        s.repair_harm2=checked(repair);s.keep_work=checked(keep);s.magma_mode=checked(magma)?"require":"try";s.output_format=selected_format();
        auto o=get_text(output);
        if(!o.empty())s.output_directory=u8(canonical_abs(P(o)).parent_path());
        if(s.remember_last_directory){auto i=get_text(input);if(!i.empty())s.last_input_directory=u8(canonical_abs(P(i)).parent_path());}
        return s;
    }
    P picker_parent() {
        auto i=get_text(input);
        if(!i.empty())return canonical_abs(P(i)).parent_path();
        return prefs.remember_last_directory?settings_directory(config_file,prefs.last_input_directory):P{};
    }
    void select_input(P p) {
        p=canonical_abs(p);
        if(!supported_input(p))fail("Select a chart directory or a ZIP file.");
        SetWindowTextW(input,p.c_str());
        auto existing=get_text(output);
        if(existing.empty()||(!last_suggestion.empty()&&P(existing)==last_suggestion)){
            auto parent=settings_directory(config_file,prefs.output_directory);
            if(parent.empty()||!fs::is_directory(parent))parent=p.parent_path();
            last_suggestion=suggested_output(p,parent,selected_format());SetWindowTextW(output,last_suggestion.c_str());
        }
        if(prefs.remember_last_directory)prefs.last_input_directory=u8(p.parent_path());
    }
    void browse_input(bool is_folder) {
        if(auto p=pick_path(hwnd,is_folder,picker_parent(),is_folder?L"Select chart folder":L"Select chart ZIP"))select_input(*p);
    }
    void browse_output() {
        auto o=get_text(output),i=get_text(input);
        auto parent=o.empty()?settings_directory(config_file,prefs.output_directory):canonical_abs(P(o)).parent_path();
        if(auto p=pick_path(hwnd,true,parent,L"Select parent directory for the new output")){
            last_suggestion=suggested_output(i.empty()?P{}:canonical_abs(P(i)),*p,selected_format());
            SetWindowTextW(output,last_suggestion.c_str());
        }
    }
    P read_input() {
        auto text=get_text(input);if(text.empty())fail("Select a chart folder or ZIP first.");
        auto p=canonical_abs(P(text));if(!supported_input(p))fail("Input is not an existing directory or ZIP.");
        return p;
    }
    void open_path(const P& p) {
        if(!path_exists(p))fail("Path does not exist: "+u8(p));
        auto result=ShellExecuteW(hwnd,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        if(reinterpret_cast<INT_PTR>(result)<=32)fail("Windows could not open the selected path");
    }
    void launch(const V& args,const S& label,P result_path={}) {
        if(busy())return;
        if(!nonempty(cli))fail("CH2PS4.exe is missing beside CH2PS4GUI.exe");
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        Handle read_end,write_end,standard_input;
        if(!CreatePipe(&read_end.h,&write_end.h,&sa,0))fail("Cannot create conversion log pipe");
        if(!SetHandleInformation(read_end.h,HANDLE_FLAG_INHERIT,0))fail("Cannot configure log pipe");
        standard_input.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        if(!standard_input.valid())fail("Cannot open child input stream");
        std::wstring command=quote_windows_arg(cli.wstring());
        for(auto& arg:args){command+=L' ';command+=quote_windows_arg(wide(arg));}
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.wShowWindow=SW_HIDE;si.hStdInput=standard_input.h;si.hStdOutput=write_end.h;si.hStdError=write_end.h;
        PROCESS_INFORMATION pi{};
        if(!SetTimer(hwnd,process_timer,50,nullptr))fail("Cannot start log polling");
        Handle new_job;new_job.h=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
        lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!new_job.valid()||!SetInformationJobObject(new_job.h,JobObjectExtendedLimitInformation,&lim,sizeof(lim))){
            KillTimer(hwnd,process_timer);fail("Cannot create conversion process job");
        }
        if(!CreateProcessW(cli.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,cli.parent_path().c_str(),&si,&pi)){
            auto err=GetLastError();KillTimer(hwnd,process_timer);
            fail("Cannot start CH2PS4.exe (Windows error "+std::to_string(err)+")");
        }
        Handle child,thread;child.h=pi.hProcess;thread.h=pi.hThread;
        if(!AssignProcessToJobObject(new_job.h,child.h)||ResumeThread(thread.h)==static_cast<DWORD>(-1)){
            TerminateProcess(child.h,1);WaitForSingleObject(child.h,INFINITE);
            KillTimer(hwnd,process_timer);fail("Cannot safely start conversion process tree");
        }
        job.reset(new_job.release());process.reset(child.release());pipe.reset(read_end.release());cancel_requested=false;
        write_end.reset();standard_input.reset();
        pending.clear();task=label;current_output=std::move(result_path);
        if(!current_output.empty())last_output.clear();
        say("\n> "+label+"\n");set_status(L"Running...");
        SendMessageW(progress,PBM_SETPOS,0,0);
        SetWindowLongPtrW(progress,GWL_STYLE,GetWindowLongPtrW(progress,GWL_STYLE)|PBS_MARQUEE);
        SetWindowPos(progress,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        SendMessageW(progress,PBM_SETMARQUEE,TRUE,35);update_enabled();
    }
    void cancel() {
        if(!busy()||cancel_requested)return;
        if(WaitForSingleObject(process.h,0)==WAIT_OBJECT_0){
            JOBOBJECT_BASIC_ACCOUNTING_INFORMATION a{};
            if(QueryInformationJobObject(job.h,JobObjectBasicAccountingInformation,&a,sizeof(a),nullptr)&&a.ActiveProcesses==0){poll();return;}
        }
        if(!TerminateJobObject(job.h,ERROR_CANCELLED))fail("Could not cancel conversion process tree");
        cancel_requested=true;
        say("Cancellation requested. Unpublished work or staging files may remain; existing output is not deleted.\n");
        set_status(L"Cancelling...");update_enabled();
    }
    void feed(const char* data,size_t n) {
        pending.append(data,n);
        // Decode complete lines so a split UTF-8 sequence in a pipe read is preserved.
        auto last=pending.rfind('\n');
        if(last!=S::npos){say(pending.substr(0,last+1));pending.erase(0,last+1);}
        if(pending.size()>line_cap){say(pending);pending.clear();}
    }
    void poll() {
        if(!busy())return;
        // Peek before each read and cap work per UI tick.
        size_t budget=256*1024;char buffer[8192];
        while(pipe.valid()&&budget){
            DWORD available=0;
            if(!PeekNamedPipe(pipe.h,nullptr,0,nullptr,&available,nullptr)){pipe.reset();break;}
            if(!available)break;
            auto want=static_cast<DWORD>(std::min({size_t(available),sizeof(buffer),budget}));
            DWORD got=0;
            if(!ReadFile(pipe.h,buffer,want,&got,nullptr)||!got){pipe.reset();break;}
            feed(buffer,got);budget-=got;
        }
        auto wait=WaitForSingleObject(process.h,0);
        if(wait==WAIT_TIMEOUT||budget==0)return;
        JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{};
        if(QueryInformationJobObject(job.h,JobObjectBasicAccountingInformation,&accounting,sizeof(accounting),nullptr)&&accounting.ActiveProcesses!=0)return;
        DWORD code=1;
        if(wait!=WAIT_OBJECT_0||!GetExitCodeProcess(process.h,&code))code=1;
        if(pipe.valid()){
            DWORD n=0;if(PeekNamedPipe(pipe.h,nullptr,0,nullptr,&n,nullptr)&&n)return;
        }
        if(!pending.empty()){say(pending+"\n");pending.clear();}
        process.reset();pipe.reset();job.reset();KillTimer(hwnd,process_timer);
        SendMessageW(progress,PBM_SETMARQUEE,FALSE,0);
        SetWindowLongPtrW(progress,GWL_STYLE,GetWindowLongPtrW(progress,GWL_STYLE)&~static_cast<LONG_PTR>(PBS_MARQUEE));
        SetWindowPos(progress,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        SendMessageW(progress,PBM_SETRANGE32,0,100);
        SendMessageW(progress,PBM_SETPOS,code==0&&!cancel_requested?100:0,0);
        InvalidateRect(progress,nullptr,TRUE);
        if(cancel_requested){
            say("Operation cancelled. If an output appeared before cancellation, validate it before use.\n");set_status(L"Cancelled");
        }else if(code==0){
            say(task+" completed successfully.\n");set_status(L"Completed successfully");
            std::error_code ec;
            if(!current_output.empty()&&fs::exists(current_output,ec))last_output=current_output;
        }else{
            say(task+" failed (exit "+std::to_string(code)+"). See log above.\n");set_status(L"Failed - see log");
        }
        current_output.clear();cancel_requested=false;update_enabled();
    }
    void command(int id) {
        if(id==ID_ABOUT){
            MessageBoxW(hwnd,wide("CH2PS4 "+S(version)+"\nNative Win32 GUI / C++23 CLI\nThe GUI runs the sibling CLI.").c_str(),L"About CH2PS4",MB_OK|MB_ICONINFORMATION);return;
        }
        if(id==ID_EXIT){SendMessageW(hwnd,WM_CLOSE,0,0);return;}
        if(id==ID_CANCEL){cancel();return;}
        if(busy())return;
        switch(id){
        case ID_FOLDER:browse_input(true);break;
        case ID_ZIP:browse_input(false);break;
        case ID_DEST:browse_output();break;
        case ID_INSPECT:launch({"inspect",u8(read_input())},"Inspect");break;
        case ID_CONVERT:{
            auto in=read_input();auto out_text=get_text(output);
            if(out_text.empty())fail("Select a new output path.");
            auto out=canonical_abs(P(out_text));
            if(path_exists(out))fail("Output already exists. Choose a new path.");
            if(selected_format()=="pkg"&&lower(u8(out.extension()))!=".pkg")fail("Select a new .pkg file.");
            if(!fs::is_directory(out.parent_path()))fail("Output parent directory must exist.");
            if(fs::is_directory(in)&&inside(out,in))fail("Output must be outside the input chart.");
            auto s=current_options();
            auto args=gui_convert_args(in,out,narrow(get_text(shortname)),s,config_file);
            launch(args,"Convert",out);break;
        }
        case ID_DOCTOR:launch({"doctor"},"Doctor");break;
        case ID_VALIDATE:{
            if(auto p=pick_path(hwnd,true,prefs.output_directory.empty()?P{}:settings_directory(config_file,prefs.output_directory),L"Select GP4 project folder"))
                launch({"validate",u8(canonical_abs(*p))},"Validate");
            break;
        }
        case ID_VALIDATE_PKG:{
            if(auto p=pick_path(hwnd,false,settings_directory(config_file,prefs.output_directory),L"Select a PS4 PKG file",L"*.pkg"))
                launch({"validate-pkg",u8(canonical_abs(*p))},"Validate PKG");
            break;
        }
        case ID_CLEAR:SetWindowTextW(log,L"");break;
        case ID_SAVE:{
            auto s=current_options();save_settings(config_file,s);prefs=std::move(s);
            say("Settings saved: "+u8(config_file)+"\n");set_status(L"Settings saved");break;
        }
        case ID_EDIT_INI:
            if(!path_exists(config_file))save_settings(config_file,prefs);
            open_path(config_file);break;
        case ID_RELOAD:prefs=load_settings(config_file);apply_options();say("Settings reloaded.\n");set_status(L"Settings reloaded");break;
        case ID_OPEN:if(!last_output.empty())open_path(fs::is_regular_file(last_output)?last_output.parent_path():last_output);break;
        default:break;
        }
    }
    void drop(HDROP h) {
        struct DropGuard{HDROP h;~DropGuard(){DragFinish(h);}} guard{h};
        if(busy())return;
        if(DragQueryFileW(h,0xffffffff,nullptr,0)!=1)fail("Drop one chart folder or ZIP at a time.");
        auto n=DragQueryFileW(h,0,nullptr,0);std::wstring file(static_cast<size_t>(n)+1,L'\0');
        DragQueryFileW(h,0,file.data(),n+1);file.resize(n);select_input(P(file));
    }
    static LRESULT CALLBACK wndproc(HWND h,UINT msg,WPARAM wp,LPARAM lp) noexcept {
        App* self=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->hwnd=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self)return DefWindowProcW(h,msg,wp,lp);
        try{
            switch(msg){
            case WM_CREATE:self->create();return 0;
            case WM_SIZE:self->layout();return 0;
            case WM_GETMINMAXINFO:{
                auto m=reinterpret_cast<MINMAXINFO*>(lp);
                m->ptMinTrackSize.x=self->px(665);m->ptMinTrackSize.y=self->px(600);return 0;
            }
            case WM_COMMAND:
                if(LOWORD(wp)==ID_FORMAT&&HIWORD(wp)==CBN_SELCHANGE)self->format_changed();
                else if(HIWORD(wp)==0)self->command(LOWORD(wp));return 0;
            case WM_CTLCOLOREDIT:
                SetTextColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOWTEXT));
                SetBkColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOW));
                return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
            case WM_CTLCOLORSTATIC:
                if(reinterpret_cast<HWND>(lp)==self->log){
                    SetTextColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOWTEXT));
                    SetBkColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOW));
                    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
                }break;
            case WM_TIMER:if(wp==process_timer){self->poll();return 0;}break;
            case WM_DROPFILES:self->drop(reinterpret_cast<HDROP>(wp));return 0;
            case WM_CLOSE:
                if(self->busy()){
                    MessageBoxW(h,L"A conversion or tool is still running. Wait for completion or use Cancel before closing.",L"CH2PS4",MB_OK|MB_ICONINFORMATION);return 0;
                }
                DestroyWindow(h);return 0;
            case WM_DESTROY:KillTimer(h,process_timer);PostQuitMessage(0);return 0;
            default:break;
            }
        }catch(const std::exception& e){
            self->error(e.what());if(msg==WM_CREATE)return -1;return 0;
        }catch(...){
            self->error("Unexpected GUI error");if(msg==WM_CREATE)return -1;return 0;
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
};
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&common);
    auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    if(FAILED(hr)){MessageBoxW(nullptr,L"Cannot initialize Windows dialogs.",L"CH2PS4",MB_OK|MB_ICONERROR);return 1;}
    int result=1;
    {
        App app;WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=App::wndproc;
        wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
        if(!wc.hIcon)wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        wc.hIconSm=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
        wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);wc.lpszClassName=L"CH2PS4NativeWindow";
        if(RegisterClassExW(&wc)){
            auto dc=GetDC(nullptr);int dpi=96;if(dc){dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);}
            app.dpi=dpi;
            auto title=wide("CH2PS4 "+S(version)+" - test1");
            auto hwnd=CreateWindowExW(0,wc.lpszClassName,title.c_str(),WS_OVERLAPPEDWINDOW,
                           CW_USEDEFAULT,CW_USEDEFAULT,MulDiv(780,dpi,96),MulDiv(680,dpi,96),
                           nullptr,nullptr,instance,&app);
            if(hwnd){
                ShowWindow(hwnd,show);UpdateWindow(hwnd);SetFocus(app.input);
                MSG msg{};BOOL rc=0;
                while((rc=GetMessageW(&msg,nullptr,0,0))>0){
                    if(!IsDialogMessageW(hwnd,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
                }
                result=rc<0?1:static_cast<int>(msg.wParam);
            }
        }
    }
    CoUninitialize();return result;
}
