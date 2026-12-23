#include "common.hpp"
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <random>
#include <openssl/evp.h>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
namespace ch {
S u8(const P& p){auto v=p.generic_u8string();return S(v.begin(),v.end());}
P path(std::string_view s){return P(std::u8string(s.begin(),s.end()));}
S read(const P& p,std::uint64_t cap){if(!fs::is_regular_file(p)||fs::file_size(p)>cap)fail("Missing or oversized file: "+u8(p));std::ifstream f(p,std::ios::binary); if(!f)fail("Cannot read "+u8(p)); S s((std::istreambuf_iterator<char>(f)),{});if(f.bad()||s.size()>cap)fail("Read failed: "+u8(p));return s;}
S prefix(const P& p,std::size_t n){std::ifstream f(p,std::ios::binary);if(!f)fail("Cannot read "+u8(p));S s(n,'\0');f.read(s.data(),n);s.resize(f.gcount());return s;}
void write(const P& p,const S& data){std::ofstream f(p,std::ios::binary|std::ios::trunc);if(!f||!(f.write(data.data(),data.size())))fail("Cannot write "+u8(p));f.close();if(!f)fail("Cannot finish "+u8(p));}
S trim(S s){auto a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n");return a==S::npos?S{}:s.substr(a,b-a+1);}
S lower(S s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
V split(const S& s,char c){V out;std::size_t a=0;for(;;){auto b=s.find(c,a);out.push_back(s.substr(a,b-a));if(b==S::npos)break;a=b+1;}return out;}
S join(const V& v,const S& sep){S s;for(std::size_t i=0;i<v.size();++i){if(i)s+=sep;s+=v[i];}return s;}
static S encode(uint32_t c){S s;if(c<128)s+=char(c);else if(c<2048){s+=char(0xc0|(c>>6));s+=char(0x80|(c&63));}else if(c<65536){s+=char(0xe0|(c>>12));s+=char(0x80|((c>>6)&63));s+=char(0x80|(c&63));}else{s+=char(0xf0|(c>>18));s+=char(0x80|((c>>12)&63));s+=char(0x80|((c>>6)&63));s+=char(0x80|(c&63));}return s;}
static std::vector<uint32_t> decode(const S& s){std::vector<uint32_t> out;for(size_t i=0;i<s.size();){unsigned char c=s[i++];if(c<128){out.push_back(c);continue;}unsigned n=c>=0xf0&&c<=0xf4?3:c>=0xe0&&c<=0xef?2:c>=0xc2&&c<=0xdf?1:0;if(!n||i+n>s.size())fail("Invalid UTF-8");uint32_t x=c&((1<<(6-n))-1);for(unsigned j=0;j<n;++j){auto a=static_cast<unsigned char>(s[i++]);if((a&0xc0)!=0x80)fail("Invalid UTF-8");x=x<<6|(a&63);}if(x<(n==1?128:n==2?2048:65536)||x>0x10ffff||(x>=0xd800&&x<=0xdfff))fail("Invalid UTF-8");out.push_back(x);}return out;}
struct Mapping{uint32_t code;const char* text;};
#include "unicode_tables.inc"
static S lookup(const auto& table,uint32_t c,S fallback){auto it=std::lower_bound(std::begin(table),std::end(table),c,[](const Mapping& x,uint32_t v){return x.code<v;});return it!=std::end(table)&&it->code==c?S(it->text):fallback;}
S fold(const S& s){S v;for(auto c:decode(s)){if(c<128)v+=lower(S(1,char(c)));else v+=lookup(fold_map,c,encode(c));}return v;}
S decode_text(S raw){if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);try{decode(raw);return raw;}catch(const std::exception&){} static constexpr uint32_t cp[]={0x20ac,0xfffd,0x201a,0x192,0x201e,0x2026,0x2020,0x2021,0x2c6,0x2030,0x160,0x2039,0x152,0xfffd,0x17d,0xfffd,0xfffd,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x2dc,0x2122,0x161,0x203a,0x153,0xfffd,0x17e,0x178};S s;for(unsigned char c:raw)s+=encode(c>=0x80&&c<=0x9f?cp[c-0x80]:c);return s;}
static bool reserved(const S& s){static const std::regex r("^(con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\\..*)?$",std::regex::icase);return std::regex_match(s,r);}
S valid_shortname(const S& s){if(!std::regex_match(s,std::regex("[a-z0-9]{1,26}"))||reserved(s))fail("Invalid shortname; use 1-26 lowercase ASCII letters/digits, non-reserved.");return s;}
S title_shortname(const S& s){S out;for(auto c:decode(s)){if(c<128){char a=lower(S(1,char(c)))[0];if((a>='a'&&a<='z')||(a>='0'&&a<='9'))out+=a;}else out+=lookup(ascii_map,c,"");}return valid_shortname(out.substr(0,26));}
S q(const S& s){S out="\"";constexpr char hex[]="0123456789abcdef";for(unsigned char c:s){if(c=='"'||c=='\\'){out+='\\';out+=char(c);}else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}return out+'"';}
S arr(const V& v){V a;for(auto& s:v)a.push_back(q(s));return "["+join(a,", ")+"]";}
S obj(const std::map<S,S>& m){V v;for(auto& [k,s]:m)v.push_back("  "+q(k)+": "+s);return "{\n"+join(v,",\n")+"\n}";}
P canonical_abs(P p){return fs::weakly_canonical(fs::absolute(p));}
S absstr(const P& p){return u8(canonical_abs(p));}
bool path_exists(const P& p){return fs::symlink_status(p).type()!=fs::file_type::not_found;}
bool linked(const P& p){
#ifdef _WIN32
 auto a=GetFileAttributesW(p.c_str());if(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_REPARSE_POINT))return true;
#endif
 return fs::is_symlink(fs::symlink_status(p));}
bool nonempty(const P& p){return !linked(p)&&fs::is_regular_file(p)&&fs::file_size(p)>0;}
bool inside(const P& p,const P& root){auto a=canonical_abs(p),b=canonical_abs(root);auto i=a.begin();for(auto j=b.begin();j!=b.end();++j,++i){if(i==a.end())return false;
#ifdef _WIN32
 if(fold(u8(*i))!=fold(u8(*j)))return false;
#else
 if(*i!=*j)return false;
#endif
 }return true;}
void verify_tree(const P& p){if(linked(p)||!fs::is_directory(p))fail("Unsafe directory: "+u8(p));for(auto& e:fs::recursive_directory_iterator(p)){if(linked(e.path())||(!e.is_regular_file()&&!e.is_directory()))fail("Unsupported linked/special file: "+u8(e.path()));}}
void copy_tree(const P& src,const P& dst){verify_tree(src);if(!fs::create_directory(dst))fail("Directory already exists: "+u8(dst));for(auto& e:fs::directory_iterator(src)){auto target=dst/e.path().filename();if(e.is_directory())copy_tree(e.path(),target);else fs::copy_file(e.path(),target);}}
P safe_relative(const S& s){S a=s;std::replace(a.begin(),a.end(),'\\','/');if(a.empty()||a.front()=='/'||a.find('\0')!=S::npos)fail("Unsafe path: "+s);if(a.back()=='/')a.pop_back();P out;for(auto& part:split(a,'/')){if(part.empty()||part=="."||part==".."||part.back()=='.'||part.back()==' '||reserved(part)||part.find_first_of("<>:\"|?*")!=S::npos||std::any_of(part.begin(),part.end(),[](unsigned char c){return c<32;}))fail("Unsafe path: "+s);decode(part);out/=path(part);}return out;}
void publish(const P& src,const P& dst){if(path_exists(dst))fail("Destination already exists: "+u8(dst));
#ifdef _WIN32
 if(!MoveFileExW(src.c_str(),dst.c_str(),0))fail("Cannot publish destination (Windows error "+std::to_string(GetLastError())+")");
#elif defined(__linux__) && defined(SYS_renameat2)
 if(syscall(SYS_renameat2,AT_FDCWD,src.c_str(),AT_FDCWD,dst.c_str(),1)!=0)fail("Cannot publish destination: "+u8(dst));
#else
 fs::rename(src,dst);
#endif
}
Temp::Temp(P parent,bool preserve,S tag):keep(preserve){fs::create_directories(parent);std::random_device d;for(int i=0;i<128;++i){dir=parent/path(tag+std::to_string(d())+"-"+std::to_string(d()));if(fs::create_directory(dir))return;}fail("Cannot create work directory");}
Temp::~Temp(){if(!keep){std::error_code ec;fs::remove_all(dir,ec);}}
S sha256(const P& p){std::ifstream f(p,std::ios::binary);if(!f)fail("Cannot hash "+u8(p));auto ctx=std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)>(EVP_MD_CTX_new(),EVP_MD_CTX_free);if(!ctx||EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)!=1)fail("SHA-256 initialization failed");std::vector<char> buf(1024*1024);while(f){f.read(buf.data(),buf.size());if(f.gcount()&&EVP_DigestUpdate(ctx.get(),buf.data(),f.gcount())!=1)fail("SHA-256 failed");}if(!f.eof()||f.bad())fail("Hash read failed");unsigned char hash[EVP_MAX_MD_SIZE];unsigned int len=0;if(EVP_DigestFinal_ex(ctx.get(),hash,&len)!=1||len!=32)fail("SHA-256 failed");std::ostringstream out;for(unsigned i=0;i<len;++i)out<<std::hex<<std::setw(2)<<std::setfill('0')<<int(hash[i]);return out.str();}
void signature(const P& p,const S& magic){if(!nonempty(p)||prefix(p,magic.size())!=magic)fail("Invalid or missing file signature: "+u8(p));}
}
