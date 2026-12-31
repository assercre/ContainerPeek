"""Exercise the normal area sampler, lease and reply encoder with simulated viewers.

Run python -B tests/area_load_test.py. Timings cover only the fixture's processing
of a sampled tick, not real BDS frame time or packet transport.
"""
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

src = build.ROOT / 'src'
out = build.BUILD / 'p13-load'
out.mkdir(parents=True, exist_ok=True)
read = (src / 'AreaRead.h').read_text('utf8')
code = r"""
#include "AreaLedger.h"
#include "SurveyChunks.h"
#include "ExtraWire.h"
#include <cassert>
#include <iostream>
using namespace peek;
struct BlockPos{int x,y,z;};
struct Vec3{float x,y,z;};
struct AABB{Vec3 min,max;};
struct Block{
    std::string_view id;
    std::string_view getTypeName()const{return id;}
    bool isAir()const{return false;}
};
enum class ActorType{ItemEntity,Mob};
struct Actor{
    Vec3 pos{};
    std::string_view id="minecraft:cow";
    int dim{};
    bool mRemoved=false;
    Vec3 getPosition(){return pos;}
    int getDimensionId(){return dim;}
    bool isPlayer(){return id=="minecraft:player";}
    bool isInWorld(){return true;}
    bool isAlive(){return true;}
    bool isInvisible(){return false;}
    bool isType(ActorType type){return type==ActorType::ItemEntity && id=="item";}
    bool hasType(ActorType){return true;}
    std::string_view getTypeName(){return id;}
};
struct ItemActor:Actor{
    struct Stack{
        int mCount=1;
        bool mItem=true;
        bool isNull()const{return false;}
        std::string_view getTypeName()const{return "minecraft:iron_ingot";}
        Stack const& get()const{return *this;}
    }mItem;
};
struct Region{
    int scans{},reads{},batch{},entities{};
    bool loaded=true;
    int probes=0;
    bool getChunkAt(BlockPos p){++probes;return loaded || (p.x>>4)!=0;}
    int getMinHeight(){return -64;}
    int getMaxHeight(){return 320;}
    Block getBlock(BlockPos p){
        ++scans;
        return {p.y==64 && p.x%16>=0 && p.x%16<4 && p.z>=0 && p.z<4
            ? "minecraft:barrel":"minecraft:stone"};
    }
    std::vector<Actor*> const& fetchEntities(Actor* p,AABB,bool,bool);
};
struct Player:Actor{
    Region* region;
    BlockPos feet{0,64,0};BlockPos getFeetBlockPos(){return feet;}
    std::vector<Actor*> seen;
    std::string reply;
    Region& getDimensionBlockSource(){return *region;}
    int getLevel(){return 0;}
};
std::vector<Actor*> const& Region::fetchEntities(Actor* p,AABB,bool,bool){
    ++entities;return static_cast<Player*>(p)->seen;
}
int* loadedActor(Region& r,BlockPos,Block const&){return &r.reads;}
bool pendingLoot(int){return false;}
std::optional<Preview> inspectBlock(int,Region& r,Target t,void*,bool,bool,DetailRead d){
    ++r.reads;assert(d.slot==DetailRead::counts);
    Preview v{t,false,std::vector<Slot>(27)};
    v.slots[0]=Slot{"minecraft:iron_ingot",uint8_t(r.batch+t.x/16+1)};
    return v;
}
namespace script{
    int interest;
    void send(Player& p,int,std::string s){assert(p.reply.empty());p.reply=std::move(s);}
}
""" + read[read.index('namespace peek::area'):] + r"""
using namespace peek::area;
void isolation(){
    Player p{};Region shared{},other{};p.region=&shared;
    p.pos={0,64,0};
    TickStock tick;
    Query q{1,{0,0,64,0},4,3};
    shared.loaded=false;
    assert(collect(p,q,&tick).partial && tick.entries.empty());
    shared.loaded=true;
    assert(collect(p,q,&tick).totals().stored==16);
    auto smaller=q;smaller.radius=2;
    assert(collect(p,smaller,&tick).totals().stored==9);
    auto animals=q;animals.mask=2;
    assert(!collect(p,animals,&tick).totals().sum());
    auto elsewhere=q;elsewhere.at.dim=1;
    p.dim=1;shared.batch=1;
    assert(collect(p,elsewhere,&tick).totals().stored==32);
    p.dim=0;p.region=&other;other.batch=3;
    assert(collect(p,q,&tick).totals().stored==64);
    p.region=&shared;
    assert(collect(p,q,nullptr).totals().stored==32);
    assert(tick.entries.size()==4);
    // Even a cache hit must require a verified initial ray and valid distance.
    Lease pending;
    Clock::time_point now{};
    pending.update(q.request(),now);
    pending.tick(p,{},now,&tick);
    assert(p.reply.empty());
    p.pos.x=20;
    pending.tick(p,q.at,now,&tick);
    assert(p.reply.empty() && !pending.query);
    for(int i=1;i<22;++i){q.at.x=i*16;collect(p,q,&tick);}
    assert(tick.entries.size()==16);
}
size_t run(int count,bool distinct,bool reuse){
    constexpr int rounds=120;
    Region r;
    Player players[8]{};
    Lease leases[8]{};
    Query queries[8]{};
    ItemActor loose[8]{};
    Actor cows[8][8]{};
    for(int i=0;i<count;i++){
        int x=distinct?16*i:0;
        auto& p=players[i];
        p.region=&r;p.pos={float(x),64,0};p.id="minecraft:player";
        queries[i]={i+1,{0,x,64,0},4,3};
        loose[i].id="item";loose[i].pos=p.pos;loose[i].mItem.mCount=i+1;
        p.seen={&loose[i],&p};
        for(int n=0;n<=i;n++){cows[i][n].pos=p.pos;p.seen.push_back(&cows[i][n]);}
    }
    size_t bytes=0;
    double micros=0;
    for(int epoch=0;epoch<rounds;++epoch){
        TickStock tick;
        Clock::time_point now=Clock::time_point{}+1s*epoch;
        r.batch=epoch%20;
        for(int i=0;i<count;i++)leases[i].update(queries[i].request(),now);
        auto start=Clock::now();
        for(int i=0;i<count;i++){
            auto hit=epoch?std::optional<Target>{}:queries[i].at;
            leases[i].tick(players[i],hit,now,reuse?&tick:nullptr);
        }
        micros+=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        for(int i=0;i<count;i++){
            auto& p=players[i];
            bytes+=p.reply.size();
            auto s=Sample::unpack(p.reply,i+1);
            assert(s && !s->partial && !Sample::unpack(p.reply,i+2));
            assert(s->totals().stored==16*(r.batch+1+(distinct?i:0)));
            assert(s->totals().loose==i+1 && s->population()==i+1);
            p.reply.clear();
            leases[i].tick(p,{},now+500ms,&tick);assert(p.reply.empty());
        }
    }
    int expected=distinct || !reuse?count:1;
    assert(r.reads==rounds*16*expected && r.scans==rounds*(405*expected+count));
    assert(r.entities==rounds*count);
    assert(r.probes==rounds*(4*expected+count));
    std::cout<<"viewers="<<count<<" distinct="<<distinct<<" reuse="<<reuse
        <<" inventory_reads="<<r.reads/rounds<<" lookups="<<r.scans/rounds<<" chunk_probes="<<r.probes/rounds
        <<" bytes="<<double(bytes)/rounds<<" us="<<micros/rounds<<"\n";
    return bytes;
}
int main(){
    isolation();
    for(int count:{1,4,8})for(bool distinct:{false,true}){
        auto baseline=run(count,distinct,false);
        assert(baseline==run(count,distinct,true));
    }
    std::cout<<"PASS: 120 sample ticks per case, 1/4/8 users, same and distinct sources, per-viewer isolation\n";
}
"""
(out/'area_load.cpp').write_text(code, encoding='utf8')
build.toolchain()
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/MD','/O2','/EHsc','/utf-8',
                '/I'+str(src),'area_load.cpp','/Fe:area_load.exe'],cwd=out,check=True)
subprocess.run([out/'area_load.exe'],cwd=out,check=True)
