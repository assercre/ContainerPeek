#define PEEK_CENSUS_TEST
#include "../src/MobCensus.h"
#include <cassert>
using namespace std::chrono_literals;
using namespace peek;
int main(){
    area::Census c; CensusOptions o;
    area::Census::T t{};
    using Step=area::Census::Step;
    assert(c.step(o.mode,true)==Step::Start && c.step(o.mode,false)==Step::Start);
    assert(c.step(o.corners,false)==Step::NeedBlock && c.step(o.automatic,false)==Step::Start);
    assert(c.step(o.corners,true)==Step::Mark && c.step(o.automatic,true)==Step::Mark);
    c.followArea(0,{-4,62,-4},{4,66,4},o,t);
    assert(c.linked && c.boxed && c.dimensions()=="9×5×9");
    c.zero(t);c.followArea(0,{-4,62,-4},{4,66,4},o,t);
    assert(c.zeroOnNextSample);
    c.followArea(0,{-2,62,-2},{2,66,2},o,t);
    assert(c.linked && !c.zeroOnNextSample && c.dimensions()=="5×5×5");
    c={};
    c.mark(0,{5,68,-4},o,t);assert(c.active && c.selecting && !c.boxed);
    c.corner({-2,65,3});assert(c.dimensions()=="8×4×8" && c.first.x==5);
    c.mark(0,{-2,65,3},o,t);assert(c.boxed && !c.selecting);
    assert(c.inside(-2,65,-4) && c.inside(5.99,68.99,3.99));
    assert(!c.inside(-2.01,65,-4) && !c.inside(6,68,3) && !c.inside(0,69,0) && !c.inside(0,66,4));
    c.baseline(o,t);assert(c.boxed && !c.inside(0,66,4));
    c.mark(0,{0,0,0},o,t);c.mark(1,{2,2,2},o,t);assert(c.selecting && c.dim==1);
    c.mark(1,{2,2,2},o,t);assert(c.dimensions()=="1×1×1" && !c.inside(3,2,2));
    c.begin(0,-.1,65,8,o,t);
    assert(c.x==-1 && c.inside(-9,61,0) && c.inside(7.9,69.9,16.9) && !c.inside(8,66,8) && !c.inside(0,70,8));
    area::Census::Counts v;
    for(auto id:{"minecraft:cow","player","item","armor_stand","zombie","villager","villager_v2","chest"})c.count(v,id);
    assert(v.size()==3 && v["villager_v2"]==2);
    c.record(v,t,false);assert(c.total==4 && c.events.empty());
    v.erase("cow");v["zombie"]=3;
    c.record(v,t+1s,false);assert(c.total==5 && c.events.size()==2 && c.events.front().delta==-1 && c.events.back().delta==2);
    c.record({},t+7s,false);assert(c.events.empty() && c.initial==0);
    c.record(v,t+8s,true);c.record({},t+9s,false);assert(c.events.empty());
    for(int i=10;i<50;++i)c.record({{"cow",i}},t+i*1s,false);
    assert(c.events.size()==32);
    o.changes=false;o.other=false;o.excluded.set(types::lookup("cow"));
    c.baseline(o,t);v.clear();c.count(v,"cow");c.count(v,"addon:unknown");assert(v.empty());
    c.record({},t,false);c.record({{"zombie",5}},t+1s,false);assert(c.events.empty());
}