#include "midi.hpp"
#include "midi_fixtures.hpp"
#include <iostream>
#include <stdexcept>
using namespace ch;
using namespace midi_fixtures;
static void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static void unchanged(const Bytes& s,Harm2Status want) {
    const auto r=repair_harm2_phrases(s);
    require(r.status==want,"unexpected repair status");
    require(r.midi.empty()&&r.phrases==0,"unnecessary MIDI rewrite");
}
int main(){
 int pass=0,fail=0;
 auto test=[&](const char* name,auto f){
    try{f();++pass;std::cout<<"PASS "<<name<<'\n';}
    catch(const std::exception& e){++fail;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
 };
 test("repair HARM2 and preserve HARM3 and VENUE",[]{
    auto raw=repair_case();auto result=repair_harm2_phrases(raw);
    require(result.status==Harm2Status::repaired,"repair status");
    require(result.phrases==1&&result.harm2_notes==1&&result.harm3_notes==1,"repair counts");
    require(result.midi==expected_repair(),"expected exact bytes, including all untouched tracks");
    require(raw==repair_case(),"immutable input");
 });
 test("idempotent and authored marker 105 preserved",[]{
    unchanged(expected_repair(),Harm2Status::unchanged);
 });
 test("authored marker 106 preserved",[]{
    unchanged(smf({h1(),harmony("HARM2",60,120,true,106)}),Harm2Status::unchanged);
 });
 test("HARM2 absent",[]{unchanged(smf({tempo(),h1(),venue()}),Harm2Status::unchanged);});
 test("HARM2 empty",[]{unchanged(smf({h1(),track("HARM2",{})}),Harm2Status::unchanged);});
 test("HARM3 optional",[]{
    auto r=repair_harm2_phrases(repair_case(false,false));
    require(r.status==Harm2Status::repaired&&r.harm3_notes==0,"repair without HARM3");
 });
 test("HARM1 missing",[]{unchanged(smf({harmony("HARM2")}),Harm2Status::skipped);});
 test("HARM1 missing phrases",[]{unchanged(smf({track("HARM1",{}),harmony("HARM2")}),Harm2Status::skipped);});
 test("HARM1 note 106 requires manual review",[]{
    unchanged(smf({h1({{0,480}},106),harmony("HARM2")}),Harm2Status::skipped);
 });
 test("HARM2 note crosses phrase boundary",[]{
    unchanged(smf({h1(),harmony("HARM2",450,500)}),Harm2Status::skipped);
 });
 test("HARM2 outside phrases",[]{
    unchanged(smf({h1(),harmony("HARM2",1500,1600)}),Harm2Status::skipped);
 });
 test("HARM3 not covered by selected phrases",[]{
    unchanged(smf({h1(),harmony("HARM2"),harmony("HARM3",500,600)}),Harm2Status::skipped);
 });
 test("HARM3 authored phrases unchanged",[]{
    unchanged(smf({h1(),harmony("HARM2"),harmony("HARM3",60,120,true)}),Harm2Status::skipped);
 });
 test("overlapping HARM1 phrases rejected",[]{
    unchanged(smf({h1({{0,600},{480,960}}),harmony("HARM2")}),Harm2Status::skipped);
 });
 test("unsupported harmony notes skipped",[]{
    std::vector<Event> ev;note(ev,96,60,120);
    unchanged(smf({h1(),track("HARM2",ev)}),Harm2Status::skipped);
 });
 test("adjacent phrases and note-on velocity-zero offs",[]{
    std::vector<Event> ev;note(ev,60,60,120);note(ev,60,500,600);
    ev.push_back({620,bytes({0x90,62,90})});ev.push_back({700,bytes({0x90,62,0})});
    auto result=repair_harm2_phrases(smf({h1(),track("HARM2",ev)}));
    require(result.status==Harm2Status::repaired&&result.phrases==2&&result.harm2_notes==3,"two phrases at boundary");
 });
 test("accept running-status notes without altering their meaning",[]{
    std::vector<Event> ev{{60,bytes({0x90,60,100})},{120,bytes({60,0})}};
    auto r=repair_harm2_phrases(smf({h1(),track("HARM2",ev)}));
    require(r.status==Harm2Status::repaired&&r.harm2_notes==1,"running-status repair");
    unchanged(r.midi,Harm2Status::unchanged);
 });
 test("SMF format 0 and SMPTE skipped",[]{
    unchanged(smf({h1(),harmony("HARM2")},0),Harm2Status::skipped);
    unchanged(smf({h1(),harmony("HARM2")},1,0xe728),Harm2Status::skipped);
 });
 test("truncated and trailing MIDI data skipped",[]{
    auto raw=repair_case();raw.pop_back();unchanged(raw,Harm2Status::skipped);
    raw=repair_case();raw+='x';unchanged(raw,Harm2Status::skipped);
 });
 test("duplicate harmony track skipped",[]{
    unchanged(smf({h1(),harmony("HARM2"),harmony("HARM2")}),Harm2Status::skipped);
 });
 test("unmatched note-off skipped",[]{
    unchanged(smf({h1(),track("HARM2",{{100,bytes({0x80,60,0})}})}),Harm2Status::skipped);
 });
 std::cout<<pass<<" passed, "<<fail<<" failed\n";
 return fail?1:0;
}
