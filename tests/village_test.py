"""Exercise actual frozen-selection and village link code without launching a game."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
client=(build.ROOT/'src/Client.h').read_text('utf8')
guide=(build.ROOT/'src/VillageLine.h').read_text('utf8')
code=r"""
#include "Preview.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <cassert>
#include <iostream>
using namespace peek;
struct ActorRuntimeID{uint64_t rawID;};
struct BlockPos{int x,y,z;};
struct Vec3{float x,y,z;};
#include "VillageStroke.h"
using namespace peek::camera;
struct TestActor{
    uint64_t id=123;int dim=0;bool alive=true;
    std::string name="minecraft:villager_v2";
    BlockPos pos{4,65,3};
    bool isAlive(){return alive;}
    bool isInWorld(){return true;}
    ActorRuntimeID getRuntimeID(){return {id};}
    int getDimensionId(){return dim;}
    auto const& getTypeName(){return name;}
    auto getFeetBlockPos(){return pos;}
};
struct Level {
    uint64_t tickID=0;
    TestActor* actor{};
    int lookups=0;
    auto const& getCurrentTick(){return *this;}
    auto getRuntimeEntity(ActorRuntimeID,bool){++lookups;return actor;}
};
namespace peek::village {
    inline void position(Info& i,BlockPos b){i.x=b.x;i.y=b.y;i.z=b.z;}
    uint8_t jobOf(TestActor&){return 5;}
}
struct IClientInstance {};
struct Client {
""" + client[client.index("    struct Frozen {"):client.index("    bool pinNow=")] + r"""
};
""" + guide[guide.index("struct SiteSelection"):guide.index("struct LinkEnd")] + r"""
int main(){
    TestActor a;Level world{0,&a};
    Client c;auto& pin=c.pin;
    auto snap=std::make_shared<Preview>(Preview{{0,1,64,2}});
    snap->slots.resize(27);
    for(auto& slot:snap->slots){
        slot={"minecraft:shulker_box",1};
        for(int i=0;i<27;++i)slot.contents.push_back({uint8_t(i),"minecraft:carrot",20});
    }
    snap->resident=village::Info{village::State::Linked,5,0,4,65,3,3,16,16,123};
    pin={snap,"minecraft:barrel",{},false,123};
    for(int i=0;i<1000;++i){world.tickID=i/10;pin.follow(world);}
    assert(world.lookups==100 && pin.view.get()==snap.get());
    a.pos.x=-66;world.tickID++;pin.follow(world);
    assert(pin.live->x==-66 && snap->resident->x==4);
    assert(pin.view->slots==snap->slots && pin.live->rank==3);
    for(int i=0;i<1000;++i){
        a.pos.x=i;++world.tickID;pin.follow(world);
        assert(pin.live->x==i && snap->resident->x==4);
        assert(pin.view.get()==snap.get() && pin.view->slots[8].contents.data()==snap->slots[8].contents.data());
    }
    for(int scenario=0;scenario<5;++scenario){
        world.actor=scenario==0?nullptr:&a;
        a.alive=scenario!=1;a.id=scenario==2?124:123;
        a.name=scenario==3?"minecraft:witch":"minecraft:villager_v2";a.dim=scenario==4?1:0;
        ++world.tickID;pin.follow(world);
        assert(!pin.live->runtime && pin.live->state==village::State::LastKnown);
        world.actor=&a;a.alive=true;a.id=123;a.dim=0;a.name="minecraft:villager_v2";
        ++world.tickID;pin.follow(world);
        assert(pin.live->runtime==123 && pin.live->state==village::State::Linked);
    }
    IClientInstance client;Layout l;
    for(int i=0;i<200;++i){
        l.villageColor=0xfa3017;l.villageWidth=i%4+1;
        SiteFrame f;f.show(client,pin.view->target,pin.tracked,l);
        assert(tracking && selection.runtime==123 && selection.width==l.villageWidth && selection.tint==l.villageColor);
    }
    Target work{0,3,62,11},pillow{0,11,62,41},self=forEntity(0,123);
    {SiteFrame f;f.show(client,self,123,l,{work,pillow},false,1);
     assert(tracking && selection.chief && selection.sites.bed==pillow && selection.sites.job==work);}
    {SiteFrame f;f.show(client,self,123,l,{work,pillow},false,2);assert(!selection.chief);}
    {SiteFrame f;f.show(client,work,123,l,{},false,1);assert(!selection.chief && !selection.sites.bed);}
    {SiteFrame f;f.show(client,pillow,123,l,{},true,1);assert(selection.chief && !selection.sites.job);}
    {SiteFrame f;f.show(client,self,124,l,{work,pillow},false,1);}assert(!tracking);
    {SiteFrame f;f.show(client,self,123,l,{work,Target{1,0,0,0}},false,1);}assert(!tracking);
    l.filters.disabled.set(types::lookup("bed"));
    {SiteFrame f;f.show(client,self,123,l,{work,pillow},false,1);assert(!selection.chief && !selection.sites.bed);}
    l.filters.disabled.reset();
    for(int mask=0;mask<8;++mask){
        l.village.bedLink=mask&1;l.village.jobLink=mask&2;l.village.residentBox=mask&4;
        {
            SiteFrame f;f.show(client,self,123,l,{work,pillow},false,1);
            assert(f.selected==bool(mask));
            if(f.selected){
                assert(f.current.chief==bool(mask&1) && f.current.sites.bed.has_value()==bool(mask&1));
                assert(f.current.sites.job.has_value()==bool(mask&2) && f.current.outline==bool(mask&4));
            }
        }
        {SiteFrame f;f.show(client,pillow,123,l,{},true,1);assert(f.selected==bool(mask&1));}
        {SiteFrame f;f.show(client,work,123,l,{},false,1);assert(f.selected==bool(mask&2));}
    }
    l.village={};
    for(int style=0;style<3;++style){
        VillageStroke s{{1,0,0},{0,1,0},{0,0,-1},.001f};
        s.box({-1,-1,-4},{1,1,-2},1);
        s.segment({0,0,-.2f},{1,0,-2},1,true,1.f,style);
        assert(s.count==(style==0?60:style==1?92:64));
        for(unsigned i=0;i<s.count;++i)assert(s.finite(s.vertices[i]));
    }
    std::cout<<"PASS: all eight independent link masks in both directions and three physical line styles\n";
    for(float depth:{.1f,1.f,3.f,16.f,64.f,100.f}){
        for(int pixels:{1,2,3,4}){
            VillageStroke s{{1,0,0},{0,1,0},{0,0,-1},.001f};
            s.segment({-2,0,-depth},{2,0,-depth},float(pixels));
            assert(s.count==4 && std::abs((s.vertices[1].y-s.vertices[0].y)/(.001f*depth)-pixels)<.01f);
            s.count=0;s.segment({0,0,1},{1,1,3},3);assert(!s.count);
            s.box({-.5f,-.5f,-depth-1},{.5f,.5f,-depth},4);
            assert(s.count==48);
            s.segment({1,1,1},{0,0,-depth},2,true);
            assert(s.count==60);
            for(unsigned i=0;i<s.count;++i)assert(s.finite(s.vertices[i]) && s.vertices[i].z<0);
        }
    }
    std::cout<<"PASS: single bed outline, dual POI selection, 24 perspective clipping and width checks\n";
    l.villageLine=false;
    {SiteFrame disabled;disabled.show(client,pin.view->target,123,l);}
    assert(!tracking);
    l.villageLine=true;
    {SiteFrame again;again.show(client,pin.view->target,123,l);}
    assert(tracking);
    pin={};{SiteFrame empty;}
    assert(!tracking);
    std::cout<<"PASS: 1000 locked frames, 100 samples, movement, unload, dimension, identity, reappearance and line reset\n";
}
"""
(build.BUILD/'village-fixture.cpp').write_text(code,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8','/I'+str(build.ROOT/'src'),'village-fixture.cpp','/Fe:village-fixture.exe')
build.run(build.BUILD/'village-fixture.exe')
