#include "../src/Preview.h"
#include "../src/PreviewStream.h"
#include "../src/Sight.h"
#include "../src/CameraRay.h"
#include "../src/Panel.h"
#include "../src/Presentation.h"
#include "../src/StatueIcons.h"
#include "../src/MenuLayout.h"
#include "../src/HudLayout.h"
#include <cassert>
#include <iostream>
#include <random>
using namespace peek;
namespace {
void testVitals(){
    PreviewStream peer,server;
    assert(server.apply(peer.advance(true)) && !server.vitals);
    peer.vitals=true;
    auto optIn=peer.advance(true);
    assert(optIn.front()=='h' && server.apply(optIn) && server.vitals);
    auto message=server.token()+"payload";
    std::string_view body(message);
    assert(message.front()=='+' && peer.consume(body) && body=="payload");
    assert(!server.apply(optIn) && server.vitals);
    assert(server.apply(peer.advance(false)) && server.paused && !server.vitals);
    body=message;assert(!peer.consume(body));
    assert(server.apply(peer.advance(true)) && server.vitals && !server.paused);
    peer.vitals=false;
    assert(server.apply(peer.advance(true)) && !server.vitals);
    assert(!server.apply(optIn) && !server.vitals);
    PreviewStream rollover{UINT32_MAX,false,true};
    assert(rollover.apply("h00000001") && rollover.vitals && !rollover.apply("+ffffffff"));

    auto put=[](Preview const& p){return encode(p,true,true,true,true,true,true);};
    auto read=[](std::string_view s){return decode(s,true,true,true,true);};
    auto test=[&](Preview const& p){
        auto b=put(p);
        assert(!b.empty() && read(b)==p && fromText(toText(b),true,true,true,true)==p);
        assert(!decode(b,true,true,true) && !decode(b,true,true,false,true) &&
               !decode(b,true,false,true,true) && !decode(b,false,true,true,true));
        assert(!fromText(toText(b),true,true,true) && !read(b+"x"));
        for(size_t n=0;n<b.size();++n)assert(!read(std::string_view(b).substr(0,n)));
        auto legacy=p;legacy.health.reset();
        auto old=encode(p,true,true,true,true,true);
        assert(old==encode(legacy,true,true,true,true,true));
        if(old.empty())assert(!legacy.resident && !legacy.info && legacy.slots.empty());
        else assert(decode(old,true,true,true)==legacy && read(old)==legacy);
    };
    Preview hp{forEntity(0,500)};
    for(auto value:{Health{0,20},Health{7,20},Health{20,20},Health{1000000,1000000}}){
        hp.health=value;
        assert(value.valid() && value.fraction()==float(value.current)/value.maximum);
        test(hp);
    }
    for(auto value:{Health{-1,1},Health{7,6},Health{0,0},Health{0,-1},Health{1,1000001}}){
        hp.health=value;assert(!value.valid() && !value.fraction() && put(hp).empty());
    }
    hp.health=Health{20,20};
    auto bytes=put(hp);
    assert(bytes.size()==26 && bytes[17]==64);
    auto bad=bytes;bad[18]=21;assert(!read(bad));
    bad=bytes;bad[22]=0;assert(!read(bad));
    bad=bytes;bad[16]=1;assert(!read(bad));
    bad=bytes;bad[11]=0;assert(!read(bad));
    hp.pendingLoot=true;assert(put(hp).empty());hp.pendingLoot=false;
    hp.target=Target{0,1,65,2};assert(put(hp).empty());
    hp.target=forEntity(0,500);
    hp.resident=village::Info{village::State::Resident,1,0,11,64,12,1,3,3};
    hp.sites.bed=Target{0,11,64,18};hp.sites.job=Target{0,9,64,18};test(hp);
    hp.sites={};hp.resident=village::Info{village::State::Curing,1,173};test(hp);
    hp.resident.reset();
    hp.info=animalStage(false);machines::breed(hp.machine,0,10,20);test(hp);
    hp.machine={};hp.info.reset();hp.slots.resize(15);
    hp.localAge=animalStage(true,-700);hp.slots[0]={"minecraft:carrot",2};test(hp);
    std::cout<<"PASS: vitals opt-in, pause, downgrade, malformed packets, health + homes, jobs, cure, breeding and cargo\n";
}
void testMobTimers(){
    using namespace village;
    using S=State;
    // Independent 26.60 world: TimerComponent.mTime stayed constant, mTimeStamp
    // was absolute, and rolled forward one full period on mHasExecuted.
    struct Observation{std::string_view id;S state;int expiry,total;};
    for(auto o:{Observation{"zombie",S::DrownWait,686,600},{"husk",S::HuskWait,688,600},
                {"skeleton",S::Freezing,490,400},{"piglin",S::PiglinTurning,393,300},
                {"piglin_brute",S::PiglinTurning,395,300},{"hoglin",S::HoglinTurning,398,300}}){
        assert(canConvert(o.id) && sourceMatches(o.state,o.id));
        auto check=[&](uint64_t now,uint64_t expiry,bool executed=false){
            return timedPhase(o.id,now,expiry,o.total,executed,false);
        };
        for(int remaining=1;remaining<=o.total;++remaining){
            auto r=check(o.expiry-remaining,o.expiry);
            assert(r && r->state==o.state && r->seconds==(remaining+19)/20);
            assert(r->valid(true) && !r->valid(false) && r->transforming() && !r->site() && !r->patient());
            if(o.state==S::PiglinTurning){
                device::VillageLines lines(*r);
                assert(r->rows()==2 && lines.rows.count==2 && lines.words[2].empty());
                assert(lines.words[0]=="转化为僵尸猪灵");
                assert(lines.words[1]=="正在僵尸化，剩余 "+std::to_string(r->seconds)+" 秒");
            }
        }
        assert(!check(0,o.expiry) && !check(2,UINT64_MAX));
        auto nearMax=check(UINT64_MAX-21,UINT64_MAX);
        assert(nearMax && nearMax->seconds==2);
        assert(!timedPhase(o.id,100,o.expiry,o.total,true,true));
        assert(!timedPhase(o.id,100,o.expiry,o.total-1,false,false));
        auto end=check(o.expiry,o.expiry);
        assert(end==check(o.expiry+1,o.expiry+o.total,true) && end==check(o.expiry+5,o.expiry));
        if(soaking(o.state)){
            auto expected=o.id=="zombie"?S::Drowning:S::ToZombie;
            assert(end && end->state==expected && end->seconds==15 && sourceMatches(expected,o.id));
        }else assert(!end);
        for(bool first:{false,true}){
            Info r{phase(o.id,first),unknown,7};
            Preview p{forEntity(0,75)};p.health=Health{8,20};p.resident=r;
            auto packet=encode(p,true,true,true,true,true,true);
            assert(!packet.empty() && decode(packet,true,true,true,true)==p);
            r.seconds=duration(r.state)+1;assert(!r.valid(true));r.seconds=0;assert(r.valid(true));
            r.job=1;assert(!r.valid(true));r.job=unknown;r.x=1;assert(!r.valid(true));
        }
    }
    assert(!timedPhase("cow",107,393,300,false,false));
    assert(!timedPhase("zombie_villager_v2",107,686,600,false,false));
    assert(!sourceMatches(S::Drowning,"husk"));
    std::cout<<"PASS: six monster timers, 2500 individual ticks, timestamp rollover, two-phase soaking and health snapshots\n";
}
void testTransitions(){
    using namespace std::chrono_literals;
    using namespace machines;
    auto origin=Clock::time_point{}+1s;
    struct Pair {std::string_view name;MachineInfo complete,partial;int slots;};
    const Pair cases[]{
        {"golden_rail",rail(false,1,9),rail(false,1,-1),0},
        {"unpowered_repeater",repeater(1,0,1),repeater(1,0,-1),0},
        {"unpowered_comparator",comparator(0,7,10,3),comparator(1,-1,-1,-1),0},
        {"beehive",hive(false,4,2),hive(false,3,-1),0},
        {"hopper",hopper(0,4,1),hopper(1,-1,-1),5},
        {"crafter",crafter(0,0,8),crafter(1,0,-1),9},
        {"mob_spawner",spawner("minecraft:blaze",120,true),spawner("minecraft:blaze",-1,false),0}
    };
    Target a{0,5,55,20},b{0,6,55,20};
    int n=0;
    for(int speed:{1,2})for(float k:{.35f,.75f,1.f,1.5f})for(bool header:{true,false})
    for(bool cap:{false,true})for(auto const& sample:cases){
        PanelMotion motion;
        Layout l;l.scale=k;l.capacity=cap;l.machineDetails=true;l.showHeader=header;
        auto step=[&](int ms,Target t,bool partial){
            Preview p{t};p.machine=partial?sample.partial:sample.complete;
            if(!partial)p.slots.resize(sample.slots);
            Plan plan;plan.build(p,sample.name,l);
            Card c=cardFor(p,410,148,l,plan);
            motion.move(c,speed,410,148,origin+std::chrono::milliseconds(ms),t,{},p.machine.readout.kind,partial);
            if(partial)assert(c.standalone && !c.meter && !plan.used && p.slots.empty());
            return c;
        };
        step(0,a,false);
        auto base=step(250,a,false);
        for(int ms:{265,282,310,335}){
            auto interim=step(ms,b,true);
            assert(PanelMotion::equal(interim.shell(),base.frame) && !interim.backdrop && !interim.freshBlock);
            assert(interim.detailTop>=base.frame.y && interim.detailTop<base.frame.y+base.frame.h);
        }
        auto current=step(350,b,false);
        assert(PanelMotion::equal(current.shell(),base.frame) && !current.backdrop && current.entryScale==1.f);
        step(360,a,true);step(412,a,true);step(462,a,true);
        auto expired=step(700,a,true);
        assert(!expired.backdrop && expired.frame.h<=base.frame.h);
        if(sample.name!="golden_rail")assert(expired.frame.h<base.frame.h);
        ++n;
    }
    for(int speed:{1,2}){
        PanelMotion motion;
        Card card,raw;
        card.frame=card.content={12,16,170,130,1,9,6,17};
        motion.move(card,speed,400,240,origin,a);
        card.frame=card.content={42,51,140,95,1,5,1,17};
        motion.move(card,speed,400,240,origin+200ms,b,{},Meter::Idle,false,&raw);
        assert(card.freshBlock && !raw.freshBlock && !raw.backdrop && !raw.tracking);
        float width=card.shell().w,alpha=card.change;
        for(int ms:{225,244,270,301}){
            auto now=origin+std::chrono::milliseconds(ms);
            assert(motion.bridge(now,speed,400,240,0));
            auto replay=raw;motion.advance(replay,now);
            assert(!replay.freshBlock && replay.change>alpha && replay.shell().w<width);
            width=replay.shell().w;alpha=replay.change;
            auto twice=raw;motion.advance(twice,now);
            assert(PanelMotion::equal(replay.shell(),twice.shell()) && twice.change==alpha);
        }
        assert(!motion.bridge(origin+305ms,speed,400,240,0));
    }
    std::cout<<"PASS: "<<n<<" complete/partial machine transitions, held frames, fixed deadline and monotonic crossfade\n";
}
void testMotion(){
    using namespace std::chrono_literals;
    using S=village::State;
    auto start=Clock::time_point{}+1s;
    auto patient=forEntity(0,51);
    for(int speed:{0,1,2}){
        device::CureMotion cure;
        auto sample=[&](S state,int ms,bool pinned=false){
            return cure.sample(patient,state,start+std::chrono::milliseconds(ms),speed,pinned);
        };
        assert(sample(S::NeedsWeakness,0)==1 && sample(S::NeedsApple,15)==1);
        assert(sample(S::Curing,40)==(speed?0.f:1.f));
        auto mid=sample(S::Curing,speed==2?380:260);
        assert(mid==(speed?.5f:1.f) && sample(S::Curing,730)==1);
        assert(sample(S::NeedsApple,750)==1 && sample(S::Curing,770)==1);
        assert(cure.sample(forEntity(0,52),S::Curing,start+780ms,speed,false)==1);
        assert(sample(S::NeedsApple,790)==1 && sample(S::Curing,800,true)==1 && sample(S::Curing,810)==1);
        cure={};assert(sample(S::NeedsApple,0)==1 && sample(S::Curing,900)==1);
        cure={};
        cure.sample(patient,S::Curing,start,speed,false,170);
        assert(!device::changeProgress(village::Info{S::Curing,1,170},cure.initialSeconds));
        cure={};sample(S::NeedsApple,0);
        cure.sample(patient,S::Curing,start+20ms,speed,false,240);
        cure.sample(patient,S::Curing,start+120ms,speed,false,180);
        assert(device::changeProgress(village::Info{S::Curing,1,180},cure.initialSeconds)==.25f);

        PanelMotion motion;
        auto chest=Target{0,10,64,30},other=Target{0,12,64,30},left=Target{0,14,64,30},right=Target{0,15,64,30};
        auto draw=[&](int ms,Target t,std::optional<Target> mate={},int size=27){
            Preview p{t};p.mate=mate;p.slots.resize(size);
            Layout l;Plan plan;plan.build(p,size==5?"hopper":"chest",l);
            auto c=cardFor(p,540,300,l,plan);
            motion.move(c,speed,540,300,start+std::chrono::milliseconds(ms),t,mate);
            return c;
        };
        auto first=draw(0,chest),fading=draw(20,chest);
        assert(first.change==1 && !fading.freshBlock);
        assert(!first.backdrop && !fading.backdrop);
        assert(speed?(first.entryScale>0.f && first.entryScale<fading.entryScale && fading.entryScale<1.f):
                     (first.entryScale==1.f && fading.entryScale==1.f));
        assert((first.frame.w<fading.frame.w)==bool(speed));
        assert(std::abs(first.frame.x+first.frame.w*.5f-fading.frame.x-fading.frame.w*.5f)<.001f);
        assert(std::abs(first.frame.y+first.frame.h*.5f-fading.frame.y-fading.frame.h*.5f)<.001f);
        auto next=draw(30,other);
        assert(!next.backdrop && !next.freshBlock && next.change==1.f);
        assert(speed?(next.entryScale>fading.entryScale && next.entryScale<1.f):next.entryScale==1.f);
        auto midCard=draw(30+(speed==2?102:58),other);
        assert(!midCard.backdrop && !midCard.freshBlock && midCard.change==1.f);
        assert(draw(240,other).change==1);
        auto a=draw(250,left,right,54);
        assert(a.freshBlock==bool(speed) && bool(a.backdrop)==bool(speed));
        auto b=draw(285,right,left,54);
        assert(!b.freshBlock && (speed?b.change>0.f && b.change<1.f:b.change==1.f));
        auto c=draw(320,left,right,54);
        assert(!c.freshBlock && (speed?c.change>b.change:c.change==1.f));
        assert(draw(460,left,right,54).change==1 && !draw(470,right,left,54).freshBlock);
        auto hopper=draw(480,chest,{},5);assert(hopper.freshBlock==bool(speed));
        auto moving=draw(525,chest,{},5);
        assert(!moving.freshBlock && bool(moving.backdrop)==bool(speed));
        assert(draw(530,Target{1,20,64,21}).change==1);
        assert(draw(570,patient).change==1 && draw(580,chest).change==1);
        assert(draw(800,other).change==1);
        motion={};
        auto rail=[&](int ms,Target t,int n){
            Preview p{t};p.machine=machines::rail(t==other,n!=0,n);
            Layout l;l.machineDetails=true;
            Plan plan;plan.build(p,"golden_rail",l);
            auto c=cardFor(p,540,300,l,plan);
            motion.move(c,speed,540,300,start+std::chrono::milliseconds(ms),t);
            return c;
        };
        auto base=rail(0,chest,9);
        assert(base.standalone && base.details);
        for(int ms:{15,44,72,108,172,204}){
            auto c=rail(ms,chest,9);
            assert(c.entryScale>=base.entryScale && c.frame.h>=base.frame.h && c.frame.w>=base.frame.w && !c.backdrop);
            base=c;
        }
        assert(base.entryScale==1.f);
        for(int ms:{216,240,276,308}){
            assert(motion.bridge(start+std::chrono::milliseconds(ms),speed,540,300,0)==bool(speed));
            if(speed)assert(PanelMotion::equal(motion.shown,base.frame));
        }
        int tick=309;
        for(auto n:{-1,8,6,-1,9,0,15,1,8}){
            auto c=rail(tick,(tick&1)?other:chest,n);
            tick+=17;
            assert(!c.freshBlock && !c.backdrop && c.change==1.f && c.entryScale==1.f);
            assert(PanelMotion::equal(c.frame,base.frame) && c.detailTop==base.detailTop);
        }
        if(speed){
            // A third, previewable block flashed through for 20 ms.
            for(int ms:{470,477,481,486,490}){
                auto between=draw(ms,left,{},5);
                assert(PanelMotion::equal(between.shell(),base.frame));
            }
            auto back=rail(491,chest,8);
            assert(!back.backdrop && !back.freshBlock && PanelMotion::equal(base.frame,back.shell()));
        }
        assert(rail(900,chest,8).entryScale==1.f); // no missing sample, just a long frame
        assert(!motion.bridge(start+1005ms,speed,540,300,0));
        assert((rail(1020,chest,9).entryScale<1.f)==bool(speed));
        assert(!motion.bridge(start+1021ms,speed,540,300,1));
        rail(1100,chest,8);assert(!motion.bridge(start+1101ms,speed,541,300,0));
    }
    std::cout<<"PASS: cure once, reload, frozen and disabled states, same-size blocks, paired seams and changing panels\n";
}
}
void checkWells(){
    using namespace std::chrono_literals;
    auto now=Clock::time_point{}+10s;
    int cases=0;
    for(int speed:{0,1,2})for(float scale:{.35f,.75f,1.5f})for(bool header:{false,true})
    for(bool cap:{false,true})for(float height:{128.f,300.f})for(bool shrinking:{false,true}){
        Layout l;l.scale=scale;l.showHeader=header;l.capacity=cap;
        PanelMotion motion;
        auto frame=[&](int size,int ms){
            Preview p{{0,size,65,3}};p.slots.resize(size);
            if(size==1)p.info=BlockInfo{InfoKind::Beacon,4};
            if(size==0)p.info=BlockInfo{InfoKind::Note,4};
            Plan plan;plan.build(p,size>1?"minecraft:chest":size?"minecraft:beacon":"minecraft:noteblock",l);
            auto c=cardFor(p,360,height,l,plan);
            motion.move(c,speed,360,height,now+std::chrono::milliseconds(ms),p.target);
            return c;
        };
        int a=shrinking?54:27,b=shrinking?27:54;
        frame(a,0);frame(a,225);
        float prev=shrinking?6.f:3.f;
        for(int ms=0;ms<=220;ms+=4){
            auto c=frame(b,250+ms);
            if(!c.flow.rows)continue;
            auto g=c.wells();
            float rows=(c.flow.bottom-g.at(0).y)/g.at(0).size;
            assert(rows>=2.99f && rows<=6.01f);
            assert(shrinking?rows<=prev+.001f:rows+.001f>=prev);
            if(!shrinking && rows<5.99f)assert(!c.showsCell(g.at(53)));
            assert(c.showsCell(g.at(0)) && c.showsCell(g.at(26)));
            if(cap)assert(c.meterTop>c.flow.bottom);
            prev=rows;
        }
        auto f=frame(b,480);
        assert(!f.backdrop && !f.flow.rows && f.wellCount==b);
        assert(motion.canReplay(now+620ms,speed,360,height,0,true));
        assert(!motion.canReplay(now+635ms,speed,360,height,0,true));
        assert(!motion.canReplay(now+485ms,speed,360,height,1,true));
        assert(!motion.canReplay(now+485ms,speed,361,height,0,true));
        for(int target:{1,0}){
            int start=target?500:1100;
            frame(target,start);
            auto mid=frame(target,start+60);
            if(speed){
                assert(mid.flow.folding() && mid.flow.origin.count==b);
                auto end=mid.flow;end.progress=1;
                auto dst=mid.wells();
                auto s=mid.shell();
                auto goal=target?dst.at(0):Cell{s.x+s.w*.5f,s.y+(s.h+s.head)*.5f,0};
                for(int i=0;i<b;++i){
                    auto x=end.fold(i,dst,s);auto t=mid.flow.fold(i,dst,s);
                    assert(t.size>0 && t.size<mid.flow.origin.at(i).size);
                    assert(x.size==0 && std::abs(x.x-goal.x-goal.size*.5f)<.001f);
                    assert(std::abs(x.y-goal.y-goal.size*.5f)<.001f);
                }
            }else assert(!mid.flow.folding());
            assert(!frame(target,start+250).flow.folding());
            frame(b,start+275);frame(b,start+540);
        }
        ++cases;
    }
    std::cout<<"PASS: "<<cases<<" row reveals, folds to payment well or center, replay bounds and hidden slots\n";
}
int main() {
    checkWells();
    testVitals();
    testMobTimers();
    testMotion();
    testTransitions();
    using namespace std::chrono_literals;
    {
        using namespace village;
        assert(profession(-1)==unknown && profession(15)==unknown && profession(14)==14 && profession(5)==5);
        assert(secondsLeft(0)==0 && secondsLeft(1)==1 && secondsLeft(20)==1 && secondsLeft(21)==2);
        assert(adjacentBed(1,0,0) && adjacentBed(-1,0,0) && adjacentBed(0,0,-1) && adjacentBed(0,0,1));
        assert(!adjacentBed(0,1,0) && !adjacentBed(1,0,1) && !adjacentBed(0,0,0));
        std::array<int,4> order{300,1,7,6};Info who{};
        assert(*findResident(order,who,[](int id){return id==300;})==300 && who.rank==1);
        assert(*findResident(order,who,[](int id){return id==7;})==7 && who.rank==3 && who.claimed==4);
        for(auto name:{"composter","barrel","lectern","grindstone","loom","smithing_table","fletching_table",
                "brewing_stand","stonecutter_block","cauldron","cartography_table","blast_furnace","smoker","lit_smoker"})
            assert(work(name));
        assert(!work("chest") && !work("crafting_table") && bed("red_bed"));
        auto wire=[&](Preview const& p){
            auto b=encode(p,true,true,true,true);
            assert(b.size()>=54 && !decode(b,true) && !decode(b,false,true));
            assert(decode(b,true,true)==p && fromText(toText(b),true,true)==p);
            for(size_t i=0;i<b.size();++i)assert(!decode(std::string_view(b).substr(0,i),true,true));
            for(size_t i:{18,19,34,35,36,37}){
                auto broken=b;broken[i]=char(0xfd);assert(!decode(broken,true,true));
            }
        };
        for(int mask=0;mask<4;++mask){
            Preview v{forEntity(0,123)};
            v.resident=Info{State::Resident,5,0,21,65,-10,1,14,16};
            if(mask&1)v.sites.job=Target{0,21,64,-15};
            if(mask&2)v.sites.bed=Target{0,-32,65,7};
            auto bytes=encode(v,true,true,true,true,true);
            assert(bytes.size()==54+12*std::popcount(unsigned(mask)));
            assert(decode(bytes,true,true,true)==v && fromText(toText(bytes),true,true,true)==v);
            if(mask)assert(!decode(bytes,true,true));
            for(size_t cut=0;cut<bytes.size();++cut)assert(!decode(std::string_view(bytes).substr(0,cut),true,true,true));
            assert(!decode(bytes+"x",true,true,true));
            auto legacy=decode(encode(v,true,true,true,true),true,true);
            assert(legacy && legacy->resident==v.resident && !legacy->sites.job && !legacy->sites.bed);
            v.sites.job=Target{1,1,64,1};assert(encode(v,true,true,true,true,true).empty());
            v.sites.job=Target{0,1,64,1};v.sites.bed=v.sites.job;assert(encode(v,true,true,true,true,true).empty());
        }
        for(int i=0;i<=int(State::Unavailable);i++){
            State s=State(i);Info v{s};
            if(v.located()){v.x=-89;v.y=64;v.z=11;}
            if(s==State::Curing)v.seconds=287;
            if(s==State::Linked || s==State::LastKnown || s==State::Unloaded || s==State::Resident){
                v.rank=1;v.claimed=2;v.population=3;
            }
            if(s==State::Linked){v.runtime=0x1234567890abcdefull;v.job=5;}
            device::VillageLines rows(v);assert(rows.rows.count==v.rows());
            Preview p{v.site()?Target{0,123,45,-60}:forEntity(0,20)};p.resident=v;
            wire(p);
            if(v.site()){
                p.slots.resize(27);p.slots[1]={"minecraft:apple",1};
                wire(p);auto old=decode(encode(p,true,true,true),true);
                assert(old && !old->resident && old->slots==p.slots);
                p.slots.clear();p.info=BlockInfo{InfoKind::Compost,4};wire(p);
            }
        }
        std::cout<<"PASS: jobs, four bed directions, V1 order, village v7 and legacy containers, malformed and truncated packets\n";
    }
    {
        auto begin=Clock::time_point{}+1s;
        Layout l;Plan plan;
        Preview large{{},false,std::vector<Slot>(54)},small{{},false,std::vector<Slot>(5)};
        for(int speed:{0,1,2})for(float w:{195.f,320.f,662.f})for(bool reverse:{false,true}){
            auto make=[&](bool big){
                auto& p=big?large:small;plan.build(p,big?"chest":"hopper",l);
                return cardFor(p,w,w*.6f,l,plan);
            };
            PanelMotion motion;
            auto a=make(reverse);motion.move(a,speed,w,w*.6f,begin);assert(!a.backdrop);
            assert(motion.waiting(begin+50ms)==bool(speed) && !motion.waiting(begin+120ms));
            auto b=make(!reverse);auto goal=b.frame;
            motion.move(b,speed,w,w*.6f,begin+10ms);
            if(speed)assert(b.backdrop && PanelMotion::equal(*b.backdrop,a.frame));
            else assert(!b.backdrop);
            auto previous=b.shell();
            auto directed=[](float prev,float v,float goal){
                return v>=std::min(prev,goal)-.0001f && v<=std::max(prev,goal)+.0001f;
            };
            for(int ms=12;ms<240;ms+=3){
                auto c=make(!reverse);
                motion.move(c,speed,w,w*.6f,begin+std::chrono::milliseconds(ms));
                auto shell=c.shell();
                assert(directed(previous.x,shell.x,goal.x) && directed(previous.y,shell.y,goal.y));
                assert(directed(previous.w,shell.w,goal.w) && directed(previous.h,shell.h,goal.h));
                assert(directed(previous.k,c.content.k,goal.k) && c.content.k==c.frame.k);
                assert(c.frame.x>=shell.x-.001f && c.frame.y>=shell.y-.001f);
                if(!c.revealing()){
                    assert(c.frame.x+c.frame.w<=shell.x+shell.w+.002f && c.frame.y+c.frame.h<=shell.y+shell.h+.002f);
                }else{
                    assert(!c.visible({shell.x+shell.w+1,shell.y+2}));
                    assert(c.visible({shell.x+shell.w/2,shell.y+shell.h/2}));
                }
                previous=shell;
                int index=reverse?53:4;auto cell=slotCell(c.content,index,false);
                assert(hoverIndex(reverse?large:small,c.content,{cell.x+.5f*cell.size,cell.y+.5f*cell.size})==index);
            }
            assert(PanelMotion::equal(motion.shown,goal));
            auto interrupt=make(reverse);motion.move(interrupt,speed,w,w*.6f,begin+250ms);
            interrupt=make(reverse);motion.move(interrupt,speed,w,w*.6f,begin+280ms);
            auto current=motion.shown;auto next=make(!reverse);motion.move(next,speed,w,w*.6f,begin+281ms);
            if(speed)assert(PanelMotion::equal(current,motion.shown));
            next=make(!reverse);motion.move(next,speed,w+1,w*.6f,begin+300ms);assert(!next.backdrop);
        }
        // One dimension can grow while the other shrinks. Crossing a second
        // block of the same shape during that trip must not restart or delay it.
        for(int speed:{1,2})for(int fps:{30,60,144,240}){
            Target a{0,1,1,1},b{0,2,1,1},c{0,3,1,1},d{0,4,1,1};
            PanelMotion motion;
            auto step=[&](Target t,int ms,float w,float h){
                Card state;
                state.content=state.frame=Grid{360-w,228-h,w,h,.875f,5,1,15};
                motion.move(state,speed,400,250,begin+std::chrono::milliseconds(ms),t);
                return state;
            };
            step(a,-250,160,48);
            step(a,0,160,48);
            auto start=step(b,10,98,130);
            assert(start.shell().w==160 && start.shell().h==48);
            int duration=speed==1?116:204;
            Grid prev=start.shell();
            for(int j=1;j*1000/fps<duration;++j){
                int elapsed=j*1000/fps;
                auto card=step(elapsed<duration/2?b:c,10+elapsed,98,130);
                auto box=card.shell();
                assert(box.w>=98 && box.w<=prev.w && box.h<=130 && box.h>=prev.h);
                assert(std::abs(box.x+box.w-360)<.001f && std::abs(box.y+box.h-228)<.001f);
                assert(card.content.k==.875f && !card.freshBlock);
                prev=box;
            }
            auto end=step(c,11+duration,98,130);
            assert(!end.backdrop && end.shell().w==98 && end.shell().h==130);
            auto same=step(d,15+duration,98,130);
            assert(!same.backdrop && same.change==1 && !same.freshBlock);
        }
        std::cout<<"PASS: directed panel resize, constant cell pitch, interruption, same-size handoff, resize and timeout\n";
    }
    {
        int samples=0;
        auto roundTrip=[&](Preview const& status){
            auto bytes=encode(status,true,true,true);
            assert(bytes.size()>=23 && !decode(bytes) && !fromText(toText(bytes)));
            assert(decode(bytes,true)==status && fromText(toText(bytes),true)==status);
            for(size_t n=0;n<bytes.size();++n)assert(!decode(std::string_view(bytes).substr(0,n),true));
            assert(!decode(bytes+"x",true));
            if(!status.slots.empty()){
                auto old=encode(status);auto plain=decode(old);
                assert(plain && plain->slots==status.slots && !plain->localAge && plain->machine.summary.empty());
                assert(decode(old,true)==plain);
            }else assert(encode(status).empty());
            ++samples;
        };
        for(int i=0;i<=15;++i){
            auto read=[&](MachineInfo machine,int n=0){
                Preview p{{0,-17,80,1},false,{}};
                p.slots.resize(n);
                if(n)p.slots[0]=Slot{"minecraft:stone",1};
                if(n==3)p.furnace=Furnace{7,12};
                p.machine=machine;
                roundTrip(p);
            };
            read(machines::furnace(154-i,1600,80+i,200),3);
            read(machines::brew(400-i,7,20),5);
            read(machines::hopper(i%2,8,i),5);
            read(machines::wire(i));
            read(machines::comparator(i%2,15-i,1,i));
            read(machines::repeater(i%4,i%2,-1));
            read(machines::crafter(1,0,i),9);
            read(machines::spawner("minecraft:zombie",15+i,i%2));
            read(machines::hive(i%2,i%6,i%4));
        }
        for(int n:{0,15}){
            Preview p{forEntity(0,12345),false,{}};
            p.slots.resize(n);
            for(auto stage:{animalStage(true,-3600),animalStage(true,-125,true),animalStage(true),animalStage(false)}){
                if(n)p.localAge=stage;else p.info=stage;
                if(!stage.level)machines::breed(p.machine,0,200,400);
                roundTrip(p);
            }
            auto bytes=encode(p,true,true,true);
            bytes[18]=3;assert(!decode(bytes,true));
            bytes[18]=0;bytes[23]=char(255);assert(!decode(bytes,true));
        }
        Preview bad{{0,101,66,33},false,{}};
        bad.machine=machines::wire(12);
        auto wire=encode(bad,true,true,true);wire[19]=16;
        assert(!decode(wire,true));
        bad.machine=machines::spawner("minecraft:creeper",202,true);
        bad.machine.readout.species="bad\nname";assert(encode(bad,true,true,true).empty());
        camera::Pose pose{0,{12,68,-2},{1,0,0}};
        auto clock=Clock::now();
        for(int reach=1;reach<=64;++reach){
            camera::Lease view;
            auto data=camera::serializeRange(pose,reach);
            assert(data.size()==58 && !view.update(data,clock));
            assert(view.update(data,clock,true) && view.reach==reach);
            assert(view.update("off",clock,true) && !view.active(clock));
            assert(view.update(camera::serialize(pose),clock) && view.reach==15);
        }
        for(auto suffix:{"00","41","zz","f","fff"}){
            camera::Lease view;
            assert(!view.update(camera::serialize(pose)+suffix,clock,true) && !view.active(clock));
        }
        std::cout<<"PASS: "<<samples<<" v5 server status round trips, truncation, legacy fallback, 64 negotiated camera ranges\n";
    }
    for(auto wax:{"","waxed_"}) for(auto stage:{"","weathered_","oxidized_","exposed_"}) {
        auto statue=std::string("minecraft:")+wax+stage+"copper_golem_statue";
        assert(statues::isStatue(statue));
    }
    for(auto id:{"minecraft:scaffolding","minecraft:copper_golem_spawn_egg","minecraft:stone","custom:copper_golem_statue","minecraft:raw_copper_golem_statue"})
        assert(!statues::isStatue(id));
    std::cout<<"PASS: 8 statue variants, scaffolding, other mods\n";
    for(auto top:{"hud_screen","hud","hud.hud_screen","hud_screen - hud_screen"})assert(gameplayTop(top));
    for(auto top:{"inventory_screen","container_screen","chest_screen","shulker_box_screen","pause_screen","chat_screen","ui://inventory",""})assert(!gameplayTop(top));
    assert(containerItemId("minecraft:lit_blast_furnace")=="minecraft:blast_furnace");
    assert(containerItemId("lit_furnace")=="minecraft:furnace");
    assert(containerItemId("lit_smoker")=="minecraft:smoker");
    assert(containerItemId("minecraft:blue_shulker_box")=="minecraft:blue_shulker_box");
    assert(containerItemId("custom:chest")=="custom:chest");
    assert(containerItemId("frame")=="minecraft:frame");
    assert(containerItemId("minecraft:glow_frame")=="minecraft:glow_frame");
    for(float w:{200.f,320.f,638.f,960.f}) for(float h:{120.f,333.f,480.f}) {
        for(float scale:{.35f,.75f,1.f,1.5f}) for(bool header:{false,true}) for(float edge:{0.f,.5f,1.f}) {
            Layout l; l.scale=scale; l.showHeader=header;l.x=l.y=l.pivotX=l.pivotY=edge;
            Preview frame{{0,5,64,1},false,{{"minecraft:diamond_sword",1,0,true}}};
            auto g=panelFor(frame,w,h,l);
            Plan record;record.build(frame,"minecraft:jukebox",l);
            auto jukebox=cardFor(frame,w,h,l,record).content;
            assert(std::abs(jukebox.w-(header?126.f:26.f)*jukebox.k)<.001f);
            assert(hoverIndex(frame,jukebox,initialPointer(jukebox))==0);
            assert(jukebox.h==g.h && jukebox.w==g.w && jukebox.x==g.x && jukebox.y==g.y);
            menu::HudLayout example;example.w=w;example.h=h;example.sample=4;
            assert(example.panel(l).w==jukebox.w);
            assert(g.columns==1 && g.rows==1 && g.head==0);
            auto cell=slotCell(g,0,false);
            assert(cell.x>=g.x && cell.y>=g.y && cell.x+cell.size<=g.x+g.w && cell.y+cell.size<=g.y+g.h);
            assert(hoverIndex(frame,g,initialPointer(g))==0);
            Preview shelf{{0,2,65,-5},false,{{"minecraft:bow",1},{},{"minecraft:apple",5}}};
            auto shelfGrid=panelFor(shelf,w,h,l);
            assert(shelfGrid.columns==3 && shelfGrid.rows==1 && !shelf.furnace);
            assert(hoverIndex(shelf,shelfGrid,initialPointer(shelfGrid))==1);
            for(int i=0;i<3;++i) {
                auto s=slotCell(shelfGrid,i,false);
                assert(s.x>=shelfGrid.x && s.x+s.size<=shelfGrid.x+shelfGrid.w);
                assert(s.y>=shelfGrid.y+shelfGrid.head && s.y+s.size<=shelfGrid.y+shelfGrid.h);
                assert(hoverIndex(shelf,shelfGrid,{s.x+s.size*.5f,s.y+s.size*.5f})==i);
            }
            if(header) assert(hoverIndex(frame,g,{g.x+11*g.k,g.y+12*g.k})==-1);
            assert(g.x>=2 && g.y>=2 && g.x+g.w<=w-1.99f && g.y+g.h<=h-1.99f);
        }
    }
    std::cout<<"PASS: 288 layouts each for item frames and shelves, title clearance and Alt focus\n";
    for(float w:{200.f,320.f,641.f,1280.f}) for(float h:{150.f,240.f,343.f,720.f}) {
        menu::HudLayout e;
        e.w=w; e.h=h; e.instructions={(w-180)/2,std::round(std::max(0.f,h*.5f-100)),180,88};
        auto r=e.instructions; r.y+=6;r.h=14;
        assert(menu::editorPanel("HUD layout",r,w,h));
        for(int n=0;n<menu::HudLayout::count;++n) for(float s:{.35f,.72f,1.f,1.5f}) for(bool header:{false,true}) {
            Layout l;
            e.sample=n;l.scale=s;l.showHeader=header;
            for (float x:{-50.f, w*.4f, w+60}) for(float y:{-50.f,h*.5f,h+30}) {
                e.place(l,x,y);
                e.selected=true;
                auto p=e.parts(l);
                for(auto r:{p.prev,p.kind,p.next,p.reset,p.done,p.tag})
                    assert(r.x>=1 && r.y>=1 && r.w>0 && r.x+r.w<=w && r.y+r.h<=h);
                auto grid=e.panel(l);
                for(int i=0;i<e.current().slots;++i){
                    auto c=slotCell(grid,i,e.current().oven);
                    assert(c.x>=grid.x-.01f && c.x+c.size<=grid.x+grid.w+.01f);
                    assert(c.y>=grid.y-.01f && c.y+c.size<=grid.y+grid.h+.01f);
                }
                assert(e.press(l,{p.next.x+3,p.next.y+3}));
                auto alt=e.parts(l);
                assert(alt.next.x==p.next.x && alt.next.y==p.next.y);
                assert(e.sample==(n+1)%e.count && e.press(l,{p.prev.x+3,p.prev.y+3}) && e.sample==n && !e.dirty);
                e.selected=false;
                p=e.parts(l);
                assert(l.x>=0 && l.x<=1 && l.y>=0 && l.y<=1);
                assert(p.box.x>=2 && p.box.y>=2 && p.box.x+p.box.w<=w-1.99f && p.box.y+p.box.h<=h-1.99f);
                assert(p.tag.x>=1 && p.tag.y>=1 && p.tag.x+p.tag.w<=w && p.tag.y+p.tag.h<=h);
            }
        }
    }
    for(float k:{.45f,.62f,.8f,1.f}) for(float width:{456.f,520.f,641.f,850.f}) {
        float left=std::round((width-std::min(640.f,width-16))*.5f);
        auto layout=menu::place(width*k,343*k,(left+6)*k,12*k,14*k);
        assert(layout && layout->entry.x+layout->entry.w < (width-left-240)*k+.1f);
        assert(layout->left>=0 && layout->top>=0);
        assert(!menu::place(width*k,343*k,(left+6)*k,80*k,14*k));
        int count=0;
        menu::buttons([&](menu::Button button){
            auto r=layout->map(button.box);
            assert(r.x>0 && r.x+r.w<width*k && r.y>0 && r.y+r.h<343*k);
            auto p=layout->local({r.x+r.w*.5f,r.y+r.h*.5f});
            int hits=0;
            menu::buttons([&](menu::Button b){ hits+=b.box.hit(p); });
            assert(hits==1 && button.box.hit(p)); ++count;
        });
        assert(count==26);
    }
    menu::Draft draft;
    draft.change(menu::Header,1); draft.change(menu::Size,1);
    draft.change(menu::Key,1); draft.change(menu::OffsetY,-1);
    assert(!draft.display.showHeader && draft.key==162 && draft.display.dy==-11 && draft.label(menu::Size)=="73%");
    draft.change(menu::Reset,1);
    assert(draft.display.showHeader && draft.display.dy==-10 && draft.key==164);
    for (int n:{3,5,9,27,54}) {
        Preview p{{-1,-1544048,65,883},false,{}};
        p.slots.resize(n);
        p.slots[0]={"minecraft:arrow",64,4,false};
        p.slots.back()={"minecraft:bow",1,-1,true};
        auto b=encode(p);
        assert(decode(b)==p);
        auto wire=toText(b);
        assert(fromText(wire)==p);
        assert(!fromText(wire+"0"));
        assert(!fromText(wire.substr(2)));
        assert(!fromText("zz"+wire.substr(2)));
        for (size_t i=0;i<b.size();++i) assert(!decode(std::string_view(b).substr(0,i)));
        assert(!decode(b+"x"));
        auto bad=b;
        bad[17]=55;
        assert(!decode(bad));
        bad=b;
        bad[22]=0;
        assert(!decode(bad));
        auto now=Clock::now();
        Recent last{p,now};
        assert(last.visible(p.target,now+1s));
        assert(!last.visible(p.target,now+1300ms));
        assert(!last.visible({1,-1544048,65,883},now+1ms));
        assert(!last.visible({-1,-1544048,65,882},now+1ms));
        assert(!last.needsUpdate(p,now+100ms));
        assert(last.needsUpdate(p,now+600ms));
        p.slots[0].count=12;
        assert(last.needsUpdate(p,now+10ms));
        p.slots.assign(n,{});
        assert(decode(encode(p))==p);
        p.pendingLoot=true;
        assert(decode(encode(p))==p);
        p.slots.back()={"minecraft:carrot",1,0,false};
        assert(encode(p).empty());
        auto grid=arrange(n,640,360,{});
        assert(grid.columns*grid.rows==n);
        assert(grid.y+grid.h<=171);
        assert(std::abs(grid.x+grid.w/2-320)<1);
        if (n==9) assert(grid.columns==3);
        for(float x:{0.f,.5f,1.f}) for(float y:{0.f,.5f,1.f}) {
            Layout l;
            l.x=x; l.y=y; l.dx=800*x-400; l.dy=400*y-200; l.scale=1.5f;
            auto small=arrange(n,180,120,l);
            assert(small.x>=2 && small.y>=2 && small.x+small.w<=178.1 && small.y+small.h<=118.1);
        }
    }
    assert(!validId("minecraft::item") && !validId("gold\n") && !validId(std::string(129,'a')));
    Preview full{{0,0,0,0},false,std::vector<Slot>(54,Slot{std::string(maxName,'a'),64,0,true})};
    assert(encode(full).size()<=maxWire && decode(encode(full))==full);
    assert(fromText(toText(encode(full)))==full);
    assert(!fromText(std::string(maxWire*2+2,'a')));
    assert(toText(std::string(maxWire+1,'a')).empty());
    Target a{0,-7,64,-2}, b{0,-6,64,-2};
    Preview large{a,false,std::vector<Slot>(54),b};
    auto mate=[&](Target t)->std::optional<Target>{if (t==a) return b; if(t==b) return a; return {};};
    for (int i=-200;i<=200;++i) {
        double x=-6.+i*.004;
        auto ray=sightLine(0,{}, {x,64.55,-5.},{0,0,1},5);
        if (std::abs(i)>15) ray.direct=i<0?a:b;
        assert(matches(large,ray));
        auto q=resolveSight(ray,mate);
        assert(q && (*q==a || *q==b));
    }
    auto over=sightLine(0,{}, {-6.,68.,-1.5},{0,-1,0},6);
    assert(resolveSight(over,mate) && matches(large,over));
    auto through=sightLine(0,Target{0,-6,64,0},{-6.,64.5,-5.},{0,0,1},5);
    assert(resolveSight(through,mate)==b && matches(large,through));
    auto front=through; front.limit=1.5; front.direct=Target{0,-6,64,-4};
    assert(!matches(large,front) && resolveSight(front,mate)==front.direct);
    auto side=sightLine(0,{}, {1.,64.5,-1.5},{-1,0,0},6);
    assert(!matches(large,side));
    assert(!resolveSight(over,[](Target)->std::optional<Target>{return {};}));
    Preview north{{2,2,0,1},false,std::vector<Slot>(54),Target{2,2,0,2}};
    auto sideways=sightLine(2,{}, {-.5,.42,2.},{1,0,0},6);
    assert(matches(north,sideways));
    assert(resolveSight(sideways,[&](Target t){return t==north.target?north.mate:std::optional<Target>{north.target};}));
    assert(!matches(north,over));
    assert((furnaceState(800,1600,100,200)==Furnace{7,11}));
    assert((furnaceState(400,800,50,100)==Furnace{7,11}));
    assert((furnaceState(0,0,0,0)==Furnace{}));
    assert((furnaceState(1,1600,300,200)==Furnace{1,22}));
    Preview oven{a,false,std::vector<Slot>(3),{},Furnace{12,7}};
    auto g=panelFor(oven,380,240,{});
    auto grab=[&](float x,float y){return hoverIndex(oven,g,{g.x+x*g.k,g.y+g.head+y*g.k});};
    assert(g.head>0 && hoverIndex(oven,g,{g.x+12*g.k,g.y+9*g.k})==-1);
    Layout compact;
    compact.showHeader=false;
    auto plain=panelFor(oven,380,240,compact);
    assert(!plain.head && std::abs(plain.h+g.head-g.h)<.01f);
    assert(std::abs(slotCell(plain,0,true).y-slotCell(g,0,true).y)<=1.01f);
    assert(grab(15,14)==0 && grab(15,50)==1 && grab(69,32)==2);
    assert(grab(15,32)==-1 && grab(39,32)==-1);
    drawGauges(g,*oven.furnace,[&](float x,float y,float w,float h,unsigned){
        assert(w>0 && h>0 && x>=g.x && y>=g.y && x+w<g.x+g.w && y+h<g.y+g.h);
    });
    assert(decode(encode(oven))==oven);
    assert(!decode(encode(oven,false))->furnace);
    large.slots[0]={"minecraft:diamond_pickaxe",1,0,true,153,1561,3,false,"挖矿","说明",{{15,4},{17,3}}};
    auto& box=large.slots[53];
    box={"minecraft:red_shulker_box",1,0,false};
    box.contents={{0,"minecraft:diamond",64,0,false},{26,"minecraft:bow",1,0,true}};
    auto encoded=encode(large);
    assert(decode(encoded)==large && fromText(toText(encoded))==large);
    auto legacy=decode(encode(large,false));
    assert(legacy && !legacy->mate && legacy->slots.size()==54 && legacy->slots.back().contents.empty());
    for(size_t i=0;i<encoded.size();++i) assert(!decode(std::string_view(encoded).substr(0,i)));
    auto panel=panelFor(large,520,320,{});
    for(int i=0;i<54;++i) {
        auto s=slotCell(panel,i,false);
        assert(hoverIndex(large,panel,{s.x+s.size*.5f,s.y+s.size*.5f})==i);
    }
    assert(std::abs(slotCell(panel,27,false).y-slotCell(panel,18,false).y-18*panel.k)<.001f);
    for (auto& slot:full.slots) {
        slot.id="minecraft:shulker_box";
        slot.title=std::string(256,'a');
        slot.lore=std::string(1024,'b');
        slot.enchants.assign(32,{1,1});
        for(uint8_t i=0;i<27;++i)slot.contents.push_back({i,std::string(128,'x'),64,0,false});
    }
    assert(decode(encode(full))==full);
    for(uint64_t id:std::array<uint64_t,4>{1,0x80000000ull,0x0000000800000001ull,0xffffffffffffffffull}) {
        auto t=forEntity(-1,id);
        assert(entityTarget(t) && runtimeId(t)==id);
        Preview view{t,false,std::vector<Slot>(6)};
        assert(matches(view,Sight{-1,t}));
        assert(!matches(view,Sight{-1,forEntity(-1,id-1)}));
        assert(!matches(view,Sight{0,t}) && !matches(view,Sight{-1,Target{-1,1,64,1}}));
        auto& bag=view.slots[1];
        bag={"minecraft:cyan_bundle",1};
        for(int n=0;n<64;++n)bag.contents.push_back({uint8_t(n),"minecraft:apple",1,0,false});
        auto wire=encode(view);
        auto oldView=view;
        oldView.target={0,12,64,-2};
        auto v2=decode(encode(oldView,true,false));
        assert(v2 && v2->slots[1].contents.empty() && v2->slots[1].id==bag.id);
        assert(!wire.empty() && decode(wire)==view && fromText(toText(wire))==view);
        for(size_t len=0;len<wire.size();++len)assert(!decode(std::string_view(wire).substr(0,len)));
        bag.contents[63].index=64;assert(encode(view).empty());
        bag.contents[63].index=32;assert(encode(view).empty());
        bag.contents[63].index=63;bag.id="minecraft:shulker_box";assert(encode(view).empty());
        bag.id="minecraft:stone";assert(encode(view).empty());
    }
    assert(isBundle("minecraft:bundle") && !isBundle("minecraft:bundle_something"));
    std::cout<<"PASS: all HUD samples, stationary switching, runtime IDs, 64-slot bundles and truncated data\n";
    std::mt19937 gen(4542);
    for (int i=0;i<30000;++i) {
        auto str=std::string(gen()%500,' ');
        for (char& c:str) c=char(gen()&255);
        auto p=decode(str);
        if (p) assert(encode(*p)==str);
        assert(fromText(toText(str))==p);
    }
    std::cout<<"OK: menu at 16 sizes, title and furnace slots, chest seams and blockers, gauges, hover targets, damage, shulkers, v1/v2, malformed packets\n";
}
