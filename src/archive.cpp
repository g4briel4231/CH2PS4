#include "common.hpp"
#if __has_include(<archive.h>) && __has_include(<archive_entry.h>)
#include <archive.h>
#include <archive_entry.h>
#else
// Minimal C ABI declarations for local Linux validation where only libarchive.so.13
// is installed. Normal developer builds use the official libarchive headers.
extern "C" {
struct archive; struct archive_entry;
archive* archive_read_new();
int archive_read_support_filter_none(archive*);
int archive_read_support_format_zip(archive*);
int archive_read_open_filename(archive*,const char*,size_t);
int archive_read_next_header(archive*,archive_entry**);
const char* archive_error_string(archive*);
const char* archive_entry_pathname_utf8(archive_entry*);
const char* archive_entry_pathname(archive_entry*);
unsigned int archive_entry_filetype(archive_entry*);
int archive_entry_is_encrypted(archive_entry*);
const char* archive_entry_symlink(archive_entry*);
const char* archive_entry_hardlink(archive_entry*);
int64_t archive_entry_size(archive_entry*);
int archive_entry_size_is_set(archive_entry*);
long archive_read_data(archive*,void*,size_t);
int archive_read_free(archive*);
}
#define ARCHIVE_OK 0
#define ARCHIVE_EOF 1
#define AE_IFREG 0100000
#define AE_IFDIR 0040000
#endif
namespace ch {
void unzip(const P& zip,const P& dst){
 if(!fs::create_directory(dst))fail("Extraction destination exists");
 auto a=std::unique_ptr<archive,decltype(&archive_read_free)>(archive_read_new(),archive_read_free);
 if(!a)fail("Cannot initialize ZIP reader");
 auto check=[&](int r){if(r!=ARCHIVE_OK)fail(S("ZIP error: ")+(archive_error_string(a.get())?archive_error_string(a.get()):"unknown"));};
 check(archive_read_support_filter_none(a.get()));check(archive_read_support_format_zip(a.get()));
#ifdef _WIN32
 check(archive_read_open_filename_w(a.get(),zip.c_str(),65536));
#else
 check(archive_read_open_filename(a.get(),zip.c_str(),65536));
#endif
 std::set<S> seen;std::map<S,S> spell;std::uint64_t total=0,count=0;std::vector<char> buffer(65536);
 archive_entry* e=nullptr;
 while(true){int ret=archive_read_next_header(a.get(),&e);if(ret==ARCHIVE_EOF)break;check(ret);
 if(++count>10000)fail("ZIP entry limit exceeded");const char* raw=archive_entry_pathname_utf8(e);if(!raw)raw=archive_entry_pathname(e);if(!raw)fail("Invalid ZIP pathname");
 auto rel=safe_relative(raw);S key=fold(u8(rel));if(!seen.insert(key).second)fail("Duplicate ZIP member: "+u8(rel));
 P part;for(auto& c:rel){part/=c;S key2=fold(u8(part)),sp=u8(part);auto [it,ok]=spell.emplace(key2,sp);if(!ok&&it->second!=sp)fail("Case-conflicting ZIP path: "+u8(rel));}
 if(archive_entry_is_encrypted(e)>0||archive_entry_symlink(e)||archive_entry_hardlink(e))fail("Unsupported encrypted or linked ZIP entry");
 auto type=archive_entry_filetype(e);auto dest=dst/rel;
 if(type==AE_IFDIR){fs::create_directories(dest);continue;}
 if(type!=AE_IFREG||!archive_entry_size_is_set(e)||archive_entry_size(e)<0)fail("Unsupported ZIP member type");
 auto size=static_cast<uint64_t>(archive_entry_size(e));if(size>4ULL*1024*1024*1024-total)fail("ZIP expanded size limit exceeded");total+=size;
 fs::create_directories(dest.parent_path());if(path_exists(dest))fail("Duplicate ZIP file");std::ofstream f(dest,std::ios::binary);if(!f)fail("Cannot create ZIP output");uint64_t received=0;while(true){auto n=archive_read_data(a.get(),buffer.data(),buffer.size());if(n<0)fail("ZIP data/CRC error");if(!n)break;received+=static_cast<uint64_t>(n);if(received>size)fail("ZIP expanded size mismatch");if(!f.write(buffer.data(),n))fail("Cannot write extracted file");}
 f.close();if(!f||received!=size)fail("ZIP extraction size mismatch");
 }
 if(!count)fail("Empty ZIP archive");
}
}
