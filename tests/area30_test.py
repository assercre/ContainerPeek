"""Compile the actual sampler and server lease with a small, deterministic world."""
from pathlib import Path
import sys, subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
build.toolchain()
out=build.BUILD/'area-fixture'
out.mkdir(exist_ok=True)
src=build.ROOT/'src'
read=(src/'AreaRead.h').read_text('utf8')
code=r"""
#include "AreaLedger.h"
#include "SurveyChunks.h"
#include <cassert>
#include <iostream>
using namespace peek;
struct BlockPos{int x,y,z;};
struct Vec3{float x,y,z;};
struct AABB{Vec3 min,max;};
struct Block{
 std::string id="stone";
 std::string_view getTypeName()const{return id;}
 bool isAir()const{return id=="air";}
};
enum class ActorType{ItemEntity,Mob};
struct Actor{
 Vec3 pos;std::string id;bool mRemoved=false;int dim=0;
 Vec3 getPosition(){return pos;}
 int getDimensionId(){return dim;}
 bool isPlayer(){return id=="player";}
 bool isInWorld(){return true;}
 bool isAlive(){return id!="dead";}
 bool isInvisible(){return id=="invisible";}
 bool isType(ActorType type){return type==ActorType::ItemEntity && id=="item";}
 bool hasType(ActorType){return true;}
 std::string_view getTypeName(){return id;}
};
struct ItemActor:Actor{
 struct Stack{int mCount=13;bool mItem=true;bool isNull()const{return false;}
   std::string getTypeName()const{return "minecraft:iron_ingot";} Stack const& get()const{return *this;}
 }mItem;
};
struct Region{
 std::vector<Actor*> actors;
 bool loaded=true;
 int probes=0;
 bool getChunkAt(BlockPos p){++probes;return loaded || (p.x>>4)!=0;}
 int getMinHeight(){return -64;}int getMaxHeight(){return 320;}
 Block getBlock(BlockPos p){assert(loaded || (p.x>>4)!=0);return {(p.y==64 && p.z==0 && (p.x==1||p.x==2))?"chest":"stone"};}
 auto& fetchEntities(Actor*,AABB,bool,bool){return actors;}
};
struct Player:Actor{Region region;BlockPos feet{0,64,0}; BlockPos getFeetBlockPos(){return feet;}Region& getDimensionBlockSource(){return region;}int getLevel(){return 0;}};
namespace wire52{
 enum class PublicKind{None,Chest};
 auto publicKind(std::string_view id){return id=="chest"?PublicKind::Chest:PublicKind::None;}
}
int block,reads;bool loot=false;
int* loadedActor(Region&,BlockPos,Block const&){return &block;}
bool pendingLoot(int){return loot;}
std::optional<Preview> inspectBlock(int,Region&,Target t,void*,bool,bool,DetailRead d){
 ++reads;assert(t.x==1 && d.slot==DetailRead::counts);
 Preview v{t,false,{Slot{"minecraft:iron_ingot",32},Slot{"minecraft:iron_ingot",19}}};
 v.mate=Target{0,2,64,0};return v;
}
namespace script{
 int interest;std::string sent;
 void send(Player&,int,std::string s){sent=s;}
}
""" + read[read.index('namespace peek::area'):] + r"""
int main(){
 using namespace peek::area;
 Query q{3,{0,0,64,0},4,3};
 assert(Query::parse(q.request())==q);
 assert(!Query::parse("A 1 0 0 64 0 999 3") && !Query::parse("A 1 0 0 -2147483648 0 2 1"));
 Player p{};p.pos={0,65,0};
 Actor cow{{-4,62,0},"cow"},cow2{{4.99f,66,0},"cow"},pig{{0,64,0},"pig"};
 Actor other{{5,65,0},"zombie"},stand{{0,65,0},"armor_stand"},me{{0,65,0},"player"};
 Actor invisible{{0,65,0},"invisible"},dead{{0,65,0},"dead"},dim{{0,65,0},"bee",false,1};
 ItemActor item{};item.id="item";item.pos={0,65,0};
 p.region.actors={&item,&cow,&cow2,&pig,&other,&stand,&me,&invisible,&dead,&dim};
 auto s=collect(p,q);
 assert(!s.partial && reads==1 && s.totals().stored==51 && s.totals().loose==13 && p.region.probes==4);
 assert(s.population()==3 && s.mobs.at("cow")==2 && s.mobs.at("pig")==1);
 {
    Query custom{23,{0,0,64,0},0,3,Target{0,4,66,0}};
    assert(Query::parse(custom.request())==custom && custom.size()=="5×3×1");
    auto inside=collect(p,custom);
    assert(inside.population()==2 && inside.totals().loose==13);
    auto swapped=custom;std::swap(swapped.at,*swapped.corner);
    assert(collect(p,swapped).population()==2 && swapped.size()==custom.size());
    auto invalid=custom;invalid.corner->y=69;
    assert(!Query::parse(invalid.request()) && collect(p,invalid).partial);
    assert(!Query::parse(custom.request()+" 0") && !Query::parse("A 1 0 0 64 0 0 3"));
    invalid.corner=Target{0,INT32_MIN,64,0};assert(!Query::parse(invalid.request()));
    Query volume{12,{0,4,66,4},0,3,Target{0,-4,62,-4}};
    assert(volume.size()=="9×5×9" && collect(p,volume).population()==3);
    auto one=custom;one.corner=one.at;
    assert(collect(p,one).totals().loose==0 && collect(p,one).population()==1);
    History h;Clock::time_point t{};
    Sample first;first.add("apple",20,true);first.add("potato",5,true);h.record(t,first);assert(!h.newDrops);
    Sample next;next.add("apple",30,true);next.add("apple",40,false);h.record(t+2s,next);
    assert(h.newDrops==10 && h.sampled==2);
    for(auto u:{0,1,2}){
        auto line=h.dropLine(loc::Lang::English,u);
        assert(line.find(u==0?"5.00/s":u==1?"300.00/min":"18000.00/h")!=std::string::npos);
    }
    h.record(t+3s,{});h.record(t+4s,first);assert(h.newDrops==35);
    h.record(t+10s,next);assert(h.newDrops==35 && h.sampled==4);
    Sample gap;gap.partial=true;h.record(t+11s,gap);h.record(t+12s,next);assert(h.newDrops==35);
    for(int i=13;i<95;++i)h.record(t+std::chrono::seconds(i),next);
    assert(h.newDrops==35 && h.sampled>60 && h.seconds()<=60);
    h.reset();h.record(t+96s,first);assert(!h.newDrops && !h.sampled && !h.rate(""));
 }
 auto wire=s.pack(3);
 assert(Sample::unpack(wire,3)->pack(3)==wire && !Sample::unpack(wire,4));
 assert(!Sample::unpack(wire+" extra",3) && !Sample::unpack("A 3 0 1 0 x -1 9",3));
 assert(!Sample::unpack("A 3 0 0 2 cow 1 cow 1",3) && !Sample::unpack("A 3 0 0 49",3));
 auto small=q;small.radius=2;small.mask=2;
 int beforeAnimals=reads;auto only=collect(p,small);assert(only.population()==1 && !only.totals().sum() && reads==beforeAnimals);
 small.mask=1;assert(!collect(p,small).population());
 loot=true;assert(collect(p,q).partial);loot=false;
 p.region.loaded=false;auto missing=collect(p,q);assert(missing.partial && !missing.totals().stored);p.region.loaded=true;
 for(int x=-24;x<=24;++x)for(int z=-24;z<=24;++z)for(int r:{2,4}){
    Query cells{1,{0,x,64,z},r,2};
    p.region.probes=0;
    auto animals=collect(p,cells);
    auto span=[](int n,int r){return int(std::floor((n+r)/16.)-std::floor((n-r)/16.))+1;};
    assert(!animals.partial && p.region.probes==span(x,r)*span(z,r));
 }
 std::cout<<"PASS: 4802 signed area positions and radii, 1-4 chunk probes, no reads in unloaded chunks\n";
 History h;Clock::time_point now{};
 h.record(now,s);assert(!h.rate(""));
 std::string iron="minecraft:iron_ingot";
 s.items[iron]={64,0};h.record(now+2s,s);assert(h.rate(iron)==0 && h.rate("")==0);
 s.items[iron]={64,4};h.record(now+4s,s);assert(h.rate(iron)==60);
 s.items.clear();h.record(now+6s,s);assert(h.rate(iron)==-640);
 for(int i=7;i<=68;++i)h.record(now+std::chrono::seconds(i),s);
 assert(h.seconds()==60 && h.rate("")==0 && h.log.size()==61);
 h.record(now+80s,s);assert(!h.rate(""));
 s.partial=true;h.record(now+82s,s);s.partial=false;h.record(now+84s,s);assert(!h.rate(""));
 for(int unit=0;unit<3;++unit)for(int mask=1;mask<=3;++mask){
    History sample;Sample a,b;
    if(mask&1)b.add(iron,3,false);
    if(mask&2)b.add(iron,3,true);
    sample.record(now,a);sample.record(now+2s,b);
    auto expected=(mask==3?3.:1.5)*(unit==0?1:unit==1?60:3600);
    assert(sample.rate(iron,unit)==expected && sample.rate("",unit)==expected);
    auto text=sample.rateLine(loc::Lang{},unit,mask&1,mask&2);
    assert(text.find(unit==0?"净增/秒":unit==1?"净增/分":"净增/小时")!=text.npos);
    assert(text.find(sample.speed(iron,unit))!=text.npos);
 }
 Lease feet;
 auto fixed=q;fixed.standing=true;assert(Query::parse(fixed.request())==fixed);
 feet.update(fixed.request(),now);p.feet={0,63,0};feet.tick(p,q.at,now);assert(script::sent.empty());
 p.feet={q.at.x,q.at.y,q.at.z};feet.tick(p,{},now);assert(script::sent==wire);script::sent.clear();
 ++p.feet.x;feet.tick(p,{},now+1s);assert(script::sent==wire);script::sent.clear();
 Lease lease;
 lease.update(q.request(),now);lease.tick(p,{},now);assert(script::sent.empty());
 lease.tick(p,q.at,now);assert(script::sent==wire);script::sent.clear();
 lease.tick(p,{},now+300ms);assert(script::sent.empty());
 lease.tick(p,{},now+1s);assert(script::sent==wire);script::sent.clear();
 lease.tick(p,{},now+3s);assert(script::sent.empty());
 lease.update(q.request(),now+12s);lease.tick(p,{},now+12s);assert(script::sent==wire);script::sent.clear();
 lease.update(q.request(),now+103s);lease.tick(p,{},now+103s);assert(script::sent.empty());
 lease.tick(p,q.at,now+103s);assert(script::sent==wire);script::sent.clear();
 lease.update(small.request(),now+104s);lease.tick(p,{},now+104s);assert(script::sent.empty());
 p.pos.x=30;lease.tick(p,small.at,now+104s);assert(script::sent.empty());
 p.pos.x=0;lease.update(q.request(),now+105s);lease.tick(p,q.at,now+105s);
 assert(!script::sent.empty());script::sent.clear();
 int last=p.region.probes;
 lease.update("A 0",now+106s);lease.tick(p,q.at,now+106s);
 assert(!lease.query && script::sent.empty() && last==p.region.probes);
 lease.update(q.request(),now+107s);lease.tick(p,{},now+107s);
 assert(script::sent.empty());
 std::cout<<"PASS area scan, names, counts, paired storage, transfer rate, expiry and bounds\n";
}
"""
(out/'area.cpp').write_text(code,encoding='utf8')
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/MD','/EHsc','/utf-8','/I'+str(src),'area.cpp','/Fe:area.exe'],cwd=out,check=True)
subprocess.run([out/'area.exe'],cwd=out,check=True)
