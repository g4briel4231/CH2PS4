#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <initializer_list>
#include <utility>

namespace midi_fixtures {
using Bytes = std::string;
struct Event { std::uint32_t tick; Bytes message; };
inline Bytes bytes(std::initializer_list<unsigned> xs) {
    Bytes s;
    for (auto x:xs) s+=static_cast<char>(x);
    return s;
}
inline void be(Bytes& out,std::uint32_t n,unsigned count) {
    for (unsigned i=count;i>0;--i)
        out+=static_cast<char>((n>>(8*(i-1)))&255);
}
inline void vlq(Bytes& out,std::uint32_t n) {
    std::uint8_t raw[4]{};
    unsigned i=3;
    raw[i]=static_cast<std::uint8_t>(n&127);
    while ((n>>=7)!=0) raw[--i]=static_cast<std::uint8_t>((n&127)|128);
    for (;i<4;++i) out+=static_cast<char>(raw[i]);
}
inline Bytes track(std::string_view name,std::vector<Event> events,std::uint32_t end=0) {
    Bytes raw=bytes({0,255,3});
    vlq(raw,static_cast<std::uint32_t>(name.size()));raw.append(name);
    std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.tick<b.tick;});
    std::uint32_t prev=0;
    for (auto& e:events){vlq(raw,e.tick-prev);raw+=e.message;prev=e.tick;}
    vlq(raw,std::max(end,prev)-prev);raw+=bytes({255,47,0});
    Bytes out="MTrk";be(out,static_cast<std::uint32_t>(raw.size()),4);return out+raw;
}
inline Bytes smf(const std::vector<Bytes>& tracks,unsigned fmt=1,unsigned division=480) {
    Bytes s="MThd";be(s,6,4);be(s,fmt,2);be(s,static_cast<std::uint32_t>(tracks.size()),2);be(s,division,2);
    for (const auto& t:tracks)s+=t;
    return s;
}
inline void note(std::vector<Event>& e,unsigned p,std::uint32_t a,std::uint32_t b,unsigned vel=100) {
    e.push_back({a,bytes({0x90,p,vel})});e.push_back({b,bytes({0x80,p,0})});
}
inline Bytes tempo() {
    return track("TEMPO",{{0,bytes({255,81,3,7,161,32})}});
}
inline Bytes venue() {
    return track("VENUE",{{480,bytes({255,1,6})+"[next]"}},960);
}
inline Bytes h1(std::initializer_list<std::pair<unsigned,unsigned>> phrases={{0,480},{480,960},{960,1440}},unsigned pitch=105) {
    std::vector<Event> ev;
    for (auto [a,b]:phrases)note(ev,pitch,a,b);
    return track("HARM1",ev,1440);
}
inline Bytes harmony(std::string_view name,unsigned start=60,unsigned end=120,bool markers=false,unsigned marker=105) {
    std::vector<Event> ev;
    if (markers)note(ev,marker,0,480);
    ev.push_back({start,bytes({255,5,2,0xC3,0xA9})});
    note(ev,60,start,end);return track(name,ev,end);
}
inline Bytes repair_case(bool already_marked=false,bool with_harm3=true) {
    std::vector<Bytes> tracks{tempo(),h1(),harmony("HARM2",60,120,already_marked)};
    if(with_harm3)tracks.push_back(harmony("HARM3",100,200));
    tracks.push_back(venue());
    return smf(tracks);
}
inline Bytes expected_repair() {
    return smf({tempo(),h1(),harmony("HARM2",60,120,true),harmony("HARM3",100,200),venue()});
}
}
