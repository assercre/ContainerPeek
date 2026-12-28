// Standalone C++20 test. No game or server files required.
#include "../src/ExtraWire.h"
#include <cassert>
#include <iostream>
#include <random>

using namespace peek;
using namespace std::chrono_literals;
namespace w=peek::wire52;
constexpr Target t{0,-323,63,217};
constexpr Clock::time_point start{};
Preview large(){
    Preview p{t};
    p.mate=neighbor(t,2);
    p.slots.assign(54,Slot{"minecraft:diamond",64});
    for(auto& s:p.slots)s.maxStack=64;
    return p;
}
void negotiate(){
    PreviewStream c,s;
    // Binary and text transports have an unchanged 9-byte envelope.
    assert(c.advance(true)=="+00000001" && s.apply(c.token()) && !s.extras && !s.vitals);
    c.vitals=true;
    assert(s.apply(c.advance(true)) && !s.extras && s.vitals && s.token()=="+00000002");
    c.extras=true;c.features=extra::bit(52)|extra::bit(49)|extra::bit(4);
    auto req=c.advance(true);
    assert(req=="x000000030009000000000008");
    assert(!s.apply(req.substr(0,24)) && !s.apply("x00000003ffffffffffffffff"));
    assert(!s.apply("x00000003000900000000000z") && !s.apply("+00000002"));
    assert(s.apply(req) && s.features==c.features && s.extras && s.vitals && !s.apply(req));
    auto body=s.token()+"frame";std::string_view rest(body);
    assert(c.consume(rest) && rest=="frame");
    assert(s.apply(c.advance(false)) && s.paused && !s.extras);
    rest=body;
    assert(!c.consume(rest));
    assert(s.apply(c.advance(true)) && !s.paused && s.extras && !c.consume(rest));
    c.revision=s.revision=UINT32_MAX;
    assert(s.apply(c.advance(true)) && s.revision==1);
}
void frames(){
    w::Sender out;
    w::Receiver rx;
    auto p=large();
    auto original=out.write(p,nullptr,start,extra::all);
    assert(uint8_t(original[0])==w::full && rx.read(original,false,1)==p);
    auto q=p;
    q.slots[53].count=13;
    auto change=out.write(q,&p,start+100ms,extra::all);
    assert(uint8_t(change[0])==w::patch && rx.read(toText(change),true,1)==q);
    assert(change.size()*5<original.size());
    std::cout<<"54-slot full "<<original.size()<<" bytes, one changed slot "<<change.size()<<" bytes\n";
    assert(!rx.read(change,false,1) && !rx.resync);
    auto r=q;r.slots[0]={};r.slots[53]={};r.extra.signal=15;
    r.slots[30]={"minecraft:diamond_sword",1};r.slots[30].maxStack=1;
    r.slots[31]={"minecraft:snowball",12};r.slots[31].maxStack=16;
    r.extra.add(8,"净吸收 2 件/秒");r.extra.mark(19,-9,65,18,0xaabbcc);
    auto cleared=out.write(r,&q,start+200ms,extra::all);
    assert(uint8_t(cleared[0])==w::patch && rx.read(cleared,false,1)==r);
    assert(!rx.read(original,false,1));
    w::Receiver lost;
    assert(lost.read(original,false,1)==p);
    assert(!lost.read(cleared,false,1) && lost.resync);
    assert(!out.due(start+599ms) && out.due(start+600ms));
    auto restored=out.write(r,&r,start+600ms,extra::all);
    assert(uint8_t(restored[0])==w::full && lost.read(restored,false,1)==r && !lost.resync);
    assert(!lost.read(change,false,2) && lost.resync && lost.read(original,false,3)==p);
    auto noDiff=out.write(q,&r,start+700ms,extra::bit(4));
    assert(uint8_t(noDiff[0])==w::full && rx.read(noDiff,false,1)==q);
    auto alt=q;alt.target.dim=alt.mate->dim=1;
    auto targetChange=out.write(alt,&q,start+800ms,extra::all);
    assert(uint8_t(targetChange[0])==w::full && rx.read(targetChange,false,1)==alt);
    Preview bare{t};
    bare.extra=r.extra;
    auto only=out.write(bare,&alt,start+900ms,extra::all);
    assert(encode(bare).empty() && uint8_t(only[0])==w::only && rx.read(only,false,1)==bare);
    Preview hp{forEntity(0,8589934593ull)};
    hp.health=Health{125,200};
    hp.extra.signal=2;
    auto vitals=out.write(hp,&bare,start+1000ms,extra::all);
    assert(rx.read(vitals,false,1)==hp && !rx.previous);
    for(size_t i=0;i<only.size();++i){
        w::Receiver bad;
        assert(!bad.read(std::string_view(only).substr(0,i),false,4) && bad.resync);
    }
    w::Receiver bad;
    assert(!bad.read(only+"!",false,4) && bad.resync);
    assert(!bad.read("ff0z",true,4) && bad.resync);
    assert(!bad.read(std::string(maxWire+1,'a'),false,4) && bad.resync);
    assert(!w::textOK("\xc0\x81") && !w::textOK("one\ntwo") && !w::textOK("\xed\xa0\x80"));
    bare.extra.marks.resize(33);
    assert(w::pack(bare,nullptr,1,true).empty());
    bare.extra={};bare.extra.add(4," ");
    bare.extra.lines[0].text.assign(141,'a');
    assert(w::pack(bare,nullptr,1,true).empty());
    assert(w::successor(UINT32_MAX)==1 && w::newer(1,UINT32_MAX) && !w::newer(UINT32_MAX,1));
}
void deepStorage(){
    Preview p{t};p.slots.resize(5);
    Slot bundle{"minecraft:bundle",1};
    bundle.contents.push_back({8,"minecraft:apple",5});
    Slot middle{"minecraft:bundle",1};
    middle.contents.push_back({2,bundle.id,1});
    middle.contents.back().nestedDetail.push_back(bundle);
    auto& outer=p.slots[2];
    outer={"minecraft:shulker_box",1};
    outer.contents.push_back({16,middle.id,1});
    outer.contents.back().nestedDetail.push_back(middle);
    p.machine=machines::hopper(0,5,0);
    w::Receiver rx;
    auto d=w::pack(p,nullptr,1,true);
    assert(rx.read(d,false,1)==p);
    auto q=p;
    q.slots[2].contents[0].nestedDetail[0].contents[0].nestedDetail[0].contents[0].count=9;
    q.machine=machines::hopper(0,4,1);
    auto changed=w::pack(q,&p,2,true);
    assert(uint8_t(changed[0])==w::patch && rx.read(changed,false,1)==q);
    auto r=q;r.machine=machines::hopper(0,2,1);
    auto meter=w::pack(r,&q,3,true);
    assert(uint8_t(meter[0])==w::patch && rx.read(meter,false,1)==r);
    auto shallow=w::pack(r,nullptr,4,false);
    r.slots[2].contents[0].nestedDetail.clear();
    assert(rx.read(shallow,false,1)==r);
    assert(decode(encode(r,true,true,true,true,true,true),true,true,true,true)==r);
}
void randomSlots(){
    w::Sender out;w::Receiver rx;
    std::mt19937 rnd(35);
    auto p=large();
    for(int i=0;i<2000;++i){
        auto q=p;
        for(unsigned j=0,n=1+rnd()%13;j<n;++j){
            auto& s=q.slots[rnd()%q.slots.size()];
            if(rnd()%4==0)s={};
            else s={(rnd()%2?"minecraft:copper_ingot":"minecraft:iron_ingot"),uint8_t(1+rnd()%64)};
        }
        q.extra.signal=int(rnd()%17)-1;
        auto next=out.write(q,i?&p:nullptr,start+i*50ms,extra::all);
        if(i%12==0)assert(uint8_t(next[0])==w::full);
        assert(rx.read(i%2?toText(next):next,i%2,1)==q);
        p=std::move(q);
    }
}
void sharing(){
    using K=w::PublicKind;
    assert(w::publicKind("minecraft:ender_chest")==K::None);
    assert(w::publicKind("addon:chest")==K::None);
    assert(w::publicKind("minecraft:chest")==K::Chest);
    assert(w::publicKind("minecraft:lit_furnace")==K::Furnace);
    int reads=0;
    auto sample=[&](){++reads;return std::optional(large());};
    w::TickCache one;
    auto first=one.get(t,K::Chest,1,sample);
    first->slots[0]={};first->extra.add(4,"private");
    auto second=one.get(t,K::Chest,1,sample);
    assert(reads==1 && second==large());
    one.get(t,K::Chest,2,sample);
    one.get({1,t.x,t.y,t.z},K::Chest,1,sample);
    one.get(t,K::None,1,sample);
    one.get(forEntity(0,12),K::Chest,1,sample);
    assert(reads==5);
    w::TickCache another;
    auto loot=[&](){++reads;return std::optional(Preview{t,true,std::vector<Slot>(27)});};
    another.get(t,K::Chest,1,loot);
    another.get(t,K::Chest,1,loot);
    another.get(t,K::Chest,1,sample);
    assert(reads==8);
    w::Poll poll;
    assert(!poll.defer(t,K::Chest,start,false));
    assert(poll.defer(t,K::Chest,start+100ms,true));
    assert(!poll.defer(t,K::Chest,start+175ms,true));
    assert(!poll.defer(t,K::Chest,start+180ms,false));
    assert(!poll.defer(t,K::Hopper,start+185ms,true));
    assert(!poll.defer(t,K::Chest,start+190ms,true));
    w::Backoff back;
    back.failed(t,start);
    assert(back.skip(t,start+749ms) && !back.skip(t,start+750ms));
    assert(!back.skip({1,t.x,t.y,t.z},start+20ms));
}
void extendedLines(){
    PreviewStream client,server;
    client.extras=true;client.features=extra::bit(21)|extra::bit(48);
    assert(server.apply(client.advance(true)) && !server.wide);
    client.wide=true;
    auto command=client.advance(true);
    assert(command.front()=='w' && server.apply(command) && server.wide);
    assert(!server.apply(command));
    Preview p=large();
    p.extra.wideDetails=true;
    for(int i=0;i<120;++i)p.extra.add(21,"Offer "+std::to_string(i));
    assert(p.extra.lines.size()==96);
    w::Sender sender;
    w::Receiver receiver,legacy;
    auto a=sender.write(p,nullptr,start,server.features,server.wide);
    assert(!a.empty() && receiver.read(a,false,client.revision,true)==p);
    assert(!legacy.read(a,false,client.revision) && legacy.resync);
    auto q=p;q.extra.lines[84].text="replenished";
    q.slots[33].count=12;
    auto b=sender.write(q,&p,start+70ms,server.features,true);
    assert(uint8_t(b.front())==w::patch && receiver.read(toText(b),true,client.revision,true)==q);
    assert(!receiver.read(a,false,client.revision,true));
    auto over=q.extra;over.lines.push_back({21,"overflow"});
    std::string scratch;
    assert(!w::writeExtra(scratch,over,true));
    assert(!w::writeExtra(scratch,p.extra));
    assert(server.apply(client.advance(false)) && server.paused && !server.wide);
    assert(server.apply(client.advance(true)) && server.wide);
    client.wide=false;
    assert(server.apply(client.advance(true)) && !server.wide);
    std::cout<<"PASS: 24/96 negotiated bounds, extended binary + text deltas, pause and fallback\n";
}
int main(){
    extendedLines();
    negotiate();frames();deepStorage();randomSlots();sharing();
    std::cout<<"transport52 passed: 2000 mixed frames, nonce revisions, resync, layering, sharing and cadence\n";
}
