#define PEEK_NATURE_TEST
#include "../src/ExtraNature.h"
#include "../src/Presentation.h"
#include "../src/Diagnostics30.h"
#include "../src/ContainerTitle.h"
#include <cassert>
#include <iostream>
#include <sstream>
#include "../src/ServerPerf.h"
using namespace peek;
using namespace std::chrono_literals;

static void testContainerTitle(){
    using extra::TitleResult;
    struct Text {std::string mUnredactedString;std::optional<std::string> mRedactedString;};
    struct Main {
        std::optional<std::string> filtered;
        std::optional<Text> custom;
        bool hasFilteredNameTag()const{return bool(filtered);}
        std::string getFilteredNameTag()const{return filtered.value();}
        bool hasCustomName()const{return bool(custom);}
        Text const& getCustomName()const{return custom.value();}
    } main;
    struct Storage {
        Text mName;
        bool custom=false;
        bool hasCustomName()const{return custom;}
    } storage;
    Preview p{{0,20,224,9},false,std::vector<Slot>(27)};
    int lookups=0;
    auto read=[&](TitleResult result,std::string expected=""){
        p.extra={};lookups=0;
        auto status=extra::addContainerTitle(p.extra,&main,[&]{++lookups;return &storage;});
        assert(status==result);
        assert(lookups==int(!main.filtered && !main.custom));
        if(expected.empty())assert(p.extra.lines.empty());
        else assert(p.extra.lines.size()==1 && p.extra.lines[0].id==2 &&
                    p.extra.lines[0].text=="@name "+expected);
    };
    // The structure has a block-entity name while its inventory is unnamed.
    main.custom=Text{"LabBox-302"};
    read(TitleResult::Added,"LabBox-302");
    wire52::Sender sender;
    wire52::Receiver receiver;
    auto t=Clock::time_point{};
    auto full=sender.write(p,nullptr,t,extra::all);
    assert(!full.empty() && receiver.read(full,false,1)==p);
    auto previous=p;
    storage={Text{"inventory-secret"},true};
    main.custom=Text{"actor-secret","红色箱子"};
    read(TitleResult::Added,"红色箱子");
    main.filtered="过滤后";
    read(TitleResult::Added,"过滤后");
    auto patch=sender.write(p,&previous,t+100ms,extra::all);
    assert(!patch.empty() && patch.find("secret")==std::string::npos && receiver.read(patch,false,1)==p);
    previous=p;
    for(auto bad:{"","   ","§cName","bad\nline","\xc0\x80"}){
        main.filtered=bad;
        read(TitleResult::Suppressed);
    }
    auto clear=sender.write(p,&previous,t+200ms,extra::all);
    assert(!clear.empty() && receiver.read(clear,false,1)==p && clear.find("secret")==std::string::npos);
    main.filtered.reset();
    main.custom->mRedactedString="";
    read(TitleResult::Suppressed);
    main.custom.reset();
    storage.mName.mRedactedString="旧容器";
    read(TitleResult::Added,"旧容器");
    storage.mName.mRedactedString="§bHidden";
    read(TitleResult::Suppressed);
    storage.mName={std::string(134,'a')};
    read(TitleResult::Added,std::string(134,'a'));
    storage.mName.mUnredactedString+='x';
    read(TitleResult::Suppressed);
    storage.custom=false;
    read(TitleResult::Missing);
}

int main(){
    testContainerTitle();
    Preview p{{0,10,40,1},false,std::vector<Slot>(27)};
    p.slots[0]={"minecraft:apple",8};
    p.slots[1]={"minecraft:diamond_sword",1};
    p.slots[2]={"minecraft:carrot",16};
    p.slots[3]={"minecraft:red_shulker_box",1};
    Layout l;l.viewMode=2;Plan plan;plan.build(p,"minecraft:chest",l);
    assert(plan.used==4 && plan.index[0]==0 && plan.index[1]==2 && plan.index[2]==1);
    auto& s=p.slots[3];assert(boxBadge(s)==0);
    for(int i=0;i<27;i++)s.contents.push_back({uint8_t(i),"minecraft:stone",64});
    assert(boxBadge(s)==27);s.deferred=true;assert(boxBadge(s)==-1);s.outerUsage=23;assert(boxBadge(s)==23);
    assert(Capacity{.75f}.color()!=Capacity{1}.color() && Capacity{0}.color()!=Capacity{.75f}.color());
    auto t=Clock::time_point{};
    extra::Production a;
    a.sample(p,t,false);
    std::swap(p.slots[1],p.slots[2]);a.sample(p,t+500ms,false);assert(!a.visible());
    p.slots[0].count=10;
    for(int i=2;i<=4;++i)a.sample(p,t+i*500ms,false);
    assert(a.in==2 && a.out==0 && a.seconds(.5)==28);
    assert(a.seconds(1.)<0 && a.summary(1.,loc::Lang::Chinese).find("装满约")==std::string::npos);
    a.sample(p,t+3s,false);assert(!a.visible());
    a.sample(p,t+4s,true);p.slots[0].count=6;
    for(int i=1;i<=4;++i)a.sample(p,t+4s+i*500ms,true);
    assert(a.in==0 && a.out==4 && a.seconds(-1)==12);
    p.slots.assign(9,{});a.sample(p,t+6200ms,true);
    assert(a.out>4 && a.seconds(-1)<0 && a.summary(-1,loc::Lang::Chinese).find("耗尽约")==std::string::npos);
    p.pendingLoot=true;a.sample(p,t+7s,true);assert(!a.active);
    extra::Trace signal;
    for(int i=0;i<2000;++i)signal.push(i%2?15:0,t+50ms*i);
    assert(signal.edges==1000 && signal.count==40 && signal.period==100);
    assert(signal.label(loc::Lang::English,1).find("2.0 GT")!=std::string::npos);
    assert(signal.label(loc::Lang::Chinese,2).find("1.0 RT")!=std::string::npos);
    signal.push(0,t+101s);assert(!signal.edges);
    extra::natural::Survey farm;
    for(int x=-4;x<=4;++x)for(int z=-4;z<=4;++z)farm.plant(x,z,7,7);
    farm.stalk(0,0,true);farm.stalk(3,-1,false);
    assert(farm.ready==81 && farm.ripe==25 && farm.panel(true).find("25/25")!=std::string::npos);
    assert(farm.bamboo[0]==1 && farm.bamboo[1]==0 && farm.reeds[1]==1);
    namespace fs=std::filesystem;
    auto dir=fs::current_path()/("diag-case-"+std::to_string(Clock::now().time_since_epoch().count()));
    assert(fs::create_directory(dir));diag30::begin(dir);assert(!diag30::safe && !diag30::previous);
    {
        using B=serverperf::Breakdown;
        B trace;
        {B::Sample off{nullptr,1};off.step(B::Send);}
        assert(!trace.total);
        trace.record(4,{0,100000,397000000,0,42000,0,0});
        trace.record(7,{0,2000000,0,0,0,8000000,0});
        assert(trace.total==2 && trace.over2==2 && trace.over10==2 && trace.over50==1);
        assert(trace.peak==397142000 && trace.peakTick==4 && trace.peakParts[B::Send]==0 && trace.maxima[B::Send]==8000000);
        assert(perf209::totals[perf209::Inventory].peak==trace.peak);
        std::ostringstream out;trace.write(out);
        assert(out.str().find("peak_tick=4 peak_ns=397142000")!=std::string::npos);
        {B::Sample partial{&trace,9};partial.step(B::Read);}
        assert(trace.total==3);
        assert(trace.reads.count==1 && !readperf::Span::current);
        {
            B::Sample sample{&trace,10};sample.step(B::Read);
            assert(readperf::Span::current==&sample.detail);
            sample.detail.crafter=sample.detail.wear=true;
            readperf::mark(readperf::Machine);
            { B nested; B::Sample local{&nested,11};local.step(B::Read);readperf::mark(readperf::Tags); }
            assert(readperf::Span::current==&sample.detail);
            readperf::mark(readperf::Identity);readperf::mark(readperf::Glint);
            readperf::mark(readperf::Durability);readperf::mark(readperf::Tags);
            readperf::mark(readperf::Slots);readperf::mark(readperf::Village);
            sample.step(B::Extra);
            assert(!readperf::Span::current);
            uint64_t duration=0;
            for(auto ns:trace.craftWear.parts)duration+=ns;
            assert(duration==sample.times[B::Read] && duration==trace.craftWear.ns);
        }
        assert(trace.reads.count==2 && trace.craftWear.count==1);
        std::ostringstream detail;trace.write(detail);
        assert(detail.str().find("CrafterWearPeak samples=1")!=std::string::npos);
        try{
            B::Sample fail{&trace,12};fail.step(B::Read);throw 12;
        }catch(int) {}
        assert(!readperf::Span::current && trace.reads.count==3);

        serverperf::StageLog log;
        for(int n:{32,1,0}){
            auto path=dir/"sample.log";log.start(path);
            for(int j=0;j<n;++j)log.push(j,"test");
            log.stop();
            std::ifstream f(path);std::string line;
            assert(f);
            for(int j=0;j<n;++j){assert(std::getline(f,line));assert(line==std::to_string(j)+" test");}
            assert(!std::getline(f,line));
        }
        log.start({});log.push(0,"off");log.stop();
        std::cout<<"PASS: Box peak breakdown, thresholds, early return, async log drain and reload\n";
    }
    std::ofstream(dir/"status.log")<<"test stage";
    assert(diag30::schedule(true));diag30::begin(dir);
    assert(diag30::safe && diag30::previous && fs::exists(dir/"previous-status.log"));
    {perf209::Timer tm{perf209::Menu,true};}
    perf209::drain();assert(perf209::totals[0].count==1);
    assert(diag30::report());diag30::end();diag30::begin(dir);assert(!diag30::safe && !diag30::previous);
    diag30::end();fs::remove_all(dir);
    std::cout<<"ContainerPeek 3.0 production, diagnostics, farm and storage checks passed\n";
}
