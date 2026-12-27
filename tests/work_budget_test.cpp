#include "../src/WorkBudget.h"
#include "../src/LastSeen.h"
#include "../src/PreviewStream.h"
#include "../src/Performance.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace peek;
using namespace std::chrono_literals;
int main(){
    auto t=Clock::time_point{}+100s;
    {
        ContainerBinding binding;
        auto make=[](int n,std::optional<Target> other={}){
            Preview p{{0,4,65,23},false,std::vector<Slot>(n)};p.mate=other;
            return std::make_shared<Preview const>(std::move(p));
        };
        Target other{0,5,65,23};
        auto a=make(27),b=make(54,other),c=make(27),oven=make(3);
        assert(binding.accepts(a,"minecraft:chest",{},true));
        assert(!binding.accepts(a,"minecraft:stone",{},false));
        assert(!binding.accepts(a,"minecraft:barrel",{},true));
        assert(!binding.accepts(a,"minecraft:chest",other,true));
        assert(binding.accepts(b,"minecraft:chest",other,true));
        assert(!binding.accepts(b,"minecraft:chest",{},true));
        assert(binding.accepts(c,"minecraft:barrel",{},true));
        assert(!binding.accepts(c,"minecraft:hopper",{},true));
        assert(binding.accepts(oven,"furnace",{},true) && binding.accepts(oven,"minecraft:lit_furnace",{},true));
        assert(binding.accepts(make(13),"custom:box",{},true));
        std::cout<<"PASS: container replacement, split/join, fresh snapshot, lit furnace and custom inventory\n";
    }
    {
        PreviewStream client,server,other;
        std::string_view unchanged="raw";
        assert(client.consume(unchanged) && unchanged=="raw");
        auto send=[&](bool enabled){
            auto token=client.advance(enabled);
            assert(server.apply(token) && server.paused==!enabled);
            assert(!server.apply(token) && !other.paused);
            return server.token();
        };
        auto accept=[&](std::string s){std::string_view bytes=s;return client.consume(bytes) && bytes=="packet";};
        auto first=send(true);
        assert(accept(first+"packet") && !accept("packet"));
        auto second=send(true),third=send(true);
        assert(!accept(first+"packet") && !accept(second+"packet") && accept(third+"packet"));
        assert(!server.apply(first) && client.revision==server.revision);
        auto off=send(false);
        for(int tick=0;tick<600;++tick)assert(server.paused && !other.paused && !accept(third+"packet"));
        auto back=send(true);
        assert(accept(back+"packet") && !accept(third+"packet") && !server.apply(off));
        for(auto bad:{"","x","-00000000","?00000009","+abcdg001","-0000001a0","+0000000"})assert(!server.apply(bad));
        server.revision=client.revision=UINT32_MAX;
        assert(send(true)=="+00000001");
        std::cout<<"PASS: two subscriptions, K off/on, stale A/B/A, malformed, legacy and rollover\n";
    }
    camera::Pose p{0,{125.25,77.25,-204.5},{0,0,1}};
    Target a{0,125,77,-201}, b{0,126,77,-201};
    {
        LastSeen saved;
        Sight ray{0,b};
        auto allowed=[](auto const&,auto const& id){return id=="minecraft:chest";};
        auto chest=[&](Target at,int n,bool contents){
            Preview v{at};v.slots.resize(n);
            if(n==54)v.mate=b;
            if(contents)v.slots[0]=Slot{"minecraft:carrot",4};
            saved.remember(std::move(v),"minecraft:chest",t);
        };
        chest(a,27,true);assert(!saved.recall(ray,t,allowed));
        chest(a,54,true);assert(saved.entries.size()==1 && saved.recall(ray,t,allowed)->slots[0].count==4);
        assert(!saved.recall(Sight{2,Target{2,b.x,b.y,b.z}},t,allowed));
        chest(a,54,false);assert(saved.entries.empty());
        chest(b,28,true);assert(saved.entries.empty());
        chest(b,27,true);assert(!saved.recall(ray,t,[](auto const&,auto const&){return false;}));
        assert(saved.entries.empty());chest(b,27,true);
        Clock::time_point measured{};
        assert(saved.recall(ray,t+32s,allowed,&measured) && measured==t);
        assert(saved.recall(ray,t+599s,allowed,&measured) && measured==t);
        assert(!saved.recall(ray,t+600s,allowed));
        for(int i=0;i<60;++i)chest({0,10+i,65,10},27,true);
        assert(saved.entries.size()==LastSeen::capacity);
        saved.reset();assert(saved.entries.empty());
        Layout l;assert(rememberEnabled(l));
        l.filters.disabled.set(types::lookup("last_seen"));assert(!rememberEnabled(l));
        std::cout<<"PASS: history label source, size, age, dimension, pairing, invalidation and capacity\n";
    }
    {
        AltTimings log;
        auto start=t;
        int reports=0;
        for(bool nested:{false,true}){
            for(unsigned i=0;i<120;++i){
                start+=10ms;
                if(i==24)log.interrupt();
                if(i==36)start+=1s;
                if(log.record(nested,start,start+(nested?2ms:1ms)))++reports;
            }
            auto& samp=nested?log.nested:log.base;
            assert(samp.frames==48 && samp.interval==480 && samp.draws==(nested?96:48));
            assert(samp.summary(nested).find("interval 10.00 ms")!=std::string::npos);
        }
        assert(log.complete() && reports==2);
        std::cout<<"PASS: bounded Alt timing samples, pause, interruption, no per-frame logs\n";
    }
    work::Relay relay;
    work::Ray memo;
    work::Display displays;
    int casts=0,reads=0,sends=0,original=0;
    auto prev=t-1s;
    auto next=t;
    auto cast=[&](){++casts;return sightLine(p.dim,a,p.eye,p.forward,cameraReach);};
    auto read=[&](Target target){
        ++reads;Preview snapshot{target};
        snapshot.slots.resize(3);snapshot.slots[0].id="minecraft:stone";snapshot.slots[0].count=1;
        return std::optional{snapshot};
    };
    constexpr int fps=144;
    camera::Lease remote;
    for(int i=0;i<fps*10;++i){
        auto now=t+std::chrono::nanoseconds(int64_t(i)*1000000000/fps);
        auto tick=i*20/fps;
        if(now>=next){next=now+80ms;++original;}
        if(relay.due(p,now)){
            if(sends)assert(now-prev<225ms);
            assert(remote.update(camera::serialize(p),now));
            prev=now;
            relay.mark(p,now);++sends;
        }
        assert(remote.active(now));
        auto ray=memo.trace(10,tick,now,p,cast);
        assert(ray.direct==a);displays.sample(a,tick,now,read);
        assert(displays.view({})->target==a);
    }
    assert(original==120 && sends==50 && casts==101 && reads==200);
    std::cout<<"10s at 144 fps / 20 tps, static: ray tests 1440 -> "<<casts
             <<", shelf samples 1440 -> "<<reads<<", pose packets "<<original<<" -> "<<sends<<"\n";
    auto now=t+10s;
    auto moved=p;moved.eye[0]+=.0001;
    assert(relay.due(moved,now));
    relay.mark(moved,now);
    assert(!relay.due(p,now+79ms) && relay.due(p,now+80ms));
    assert(relay.stop() && !relay.stop() && relay.due(moved,now));
    assert(remote.update("off",now)&&!remote.active(now));
    memo.trace(10,201,now,p,cast);
    memo.trace(10,201,now+1ms,moved,cast);
    memo.trace(11,201,now+2ms,moved,cast);
    memo.trace(11,201,now+52ms,moved,cast);
    moved.dim=2;memo.trace(11,201,now+53ms,moved,cast);
    moved.forward={1,0,0};memo.trace(11,201,now+54ms,moved,cast);
    assert(casts==107);
    {
        work::Ray moving;
        int attempts=0;
        auto miss=[&](){++attempts;return sightLine(p.dim,{},p.eye,p.forward,30);};
        moving.trace(1,10,t,p,miss,30);
        moving.trace(1,11,t+50ms,p,miss,30);
        moving.trace(1,12,t+100ms,p,miss,30);
        assert(attempts==2);
        moving.trace(1,12,t+101ms,p,miss,31); // reach change
        moving.trace(1,12,t+102ms,moved,miss,31); // movement
        moving.trace(1,11,t+103ms,moved,miss,31); // tick rollback
        assert(attempts==5);
        auto entity=[&](){++attempts;return sightLine(p.dim,forEntity(p.dim,87),p.eye,p.forward,15);};
        for(int i=0;i<20;++i)moving.trace(2,40+i,t+200ms+i*50ms,p,entity,15);
        assert(attempts==25); // moving entities retain full tick resolution
    }
    displays.sample(a,204,now,read);
    displays.sample(b,204,now+1ms,read);
    assert(displays.view({})->target==b && reads==202);
    displays.sample({},204,now+2ms,read);
    assert(!displays.view({}));
    auto getBundle=[&](Target t){Preview v{t};v.slots.push_back(Slot{"minecraft:bundle",1});return std::optional{v};};
    displays.sample(a,204,now+3ms,getBundle);
    assert(displays.bundle);
    auto one=*getBundle(a);
    one.slots[0].contents.push_back({0,"minecraft:copper_ingot",2});
    auto extra=std::make_shared<Preview const>(one);
    assert(displays.view(extra)->slots[0].contents.front().count==2);
    assert(displays.view({})->slots[0].contents.empty());
    one.slots[0].contents.front().count=7;
    extra=std::make_shared<Preview const>(one);
    assert(displays.view(extra)->slots[0].contents.front().count==7);
    displays.reset();
    assert(!displays.view({}));
    std::cout<<"PASS: movement, camera lease, tick rollover, world change, bundle updates, empty aim\n";
}
