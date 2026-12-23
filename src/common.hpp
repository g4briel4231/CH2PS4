#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <type_traits>
#include <map>
#include <memory>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace ch {
namespace fs = std::filesystem;
using S = std::string;
using P = fs::path;
using V = std::vector<S>;
using Opt = std::optional<S>;
inline constexpr auto version = "0.3.0-alpha.2";
[[noreturn]] inline void fail(const S& s) { throw std::runtime_error(s); }
S u8(const P& p);
P path(std::string_view s);
S read(const P& p, std::uint64_t cap=64ULL*1024*1024);
void write(const P& p,const S& data);
S prefix(const P& p,std::size_t n);
S trim(S s);
S lower(S s);
S fold(const S& s);
S decode_text(S raw);
S title_shortname(const S& s);
S valid_shortname(const S& s);
V split(const S& s,char c);
S join(const V& v,const S& sep);
S q(const S& s);
S arr(const V& v);
S obj(const std::map<S,S>& encoded);
S absstr(const P& p);
P canonical_abs(P p);
bool path_exists(const P& p);
bool linked(const P& p);
bool nonempty(const P& p);
bool inside(const P& p,const P& root);
void verify_tree(const P& p);
void copy_tree(const P& src,const P& dst);
P safe_relative(const S& value);
void publish(const P& src,const P& dst);
struct Temp { P dir; bool keep; explicit Temp(P parent=fs::temp_directory_path(),bool preserve=false,S tag="ch2ps4-"); ~Temp(); Temp(const Temp&)=delete; };
S sha256(const P& p);
void signature(const P& p,const S& magic);
void unzip(const P& zip,const P& dst);
P executable_location();
P home();
std::optional<P> find_exe(const S& s);
P require_exe(const S& s);
void run(const std::vector<P>& args,const P& cwd);
void console_init();
int entry(const V& argv, std::optional<P> test_pkg_backend = {});
struct Json {
    enum Kind { nil, number, boolean, string, array, object } kind=nil;
    S value;
    std::map<S,Json> members;
    std::vector<Json> items;
    const Json& at(const S& key) const;
    S str() const;
};
Json parse_json(const S&);
struct Input { S kind,name,artist,chart; V audio,songs; P folder; Opt vocal_gender; S json() const; };
Input inspect_input(const P& root);
P input_root(const P& source,const P& work);
S add_target(const P& song,const S& magma);
struct GP4 { S cid; V songs; std::size_t refs; S json() const; };
GP4 validate_gp4(const P& folder);
std::map<S,S> normalize(const P& src,const P& dst,Opt title,Opt override_name);
void verify_moggsong(const P& gp4,const V& songs);
void set_vocal_gender(const P& dta,const S& gender);
}
