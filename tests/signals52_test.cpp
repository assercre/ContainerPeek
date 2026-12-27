// Standalone circuit logic checks. Does not load a game, server or world.
#define PEEK_SIGNALS_TEST
#include "../src/ExtraSignals.h"
#include "../src/SignalLabels.h"
#include <cassert>
#include <iostream>
#include <thread>

using namespace peek::extra::circuitry;

int main(){
    for(int d=0;d<6;++d){
        auto v=offsets[d];assert(face(v.x,v.y,v.z)==d && face(-v.x,-v.y,-v.z)==(d^1));
        assert(direction(d)!="未知");
    }
    assert(face(0,0,0)<0 && direction(-1)=="未知");
    for(int shape=0;shape<6;++shape){
        int connected=0,raised=0;
        for(int d=0;d<6;++d){
            auto y=railHeight(shape,d);connected+=y>=0;raised+=y==1;
            assert((y>=0)==(railHeight(shape,d^1)>=0));
        }
        assert(connected==2 && raised==(shape>=2));
    }
    assert(railHeight(2,5)==1 && railHeight(3,4)==1 && railHeight(4,2)==1 && railHeight(5,3)==1);
    assert(railHeight(6,4)<0 && railHeight(-1,3)<0);
    assert(compare(true,3,7,4)=="7 − 4 → 3" && compare(false,0,4,9)=="4 < 9 → 0");
    assert(compare(false,4,4,4)=="4 ≥ 4 → 4" && compare(false,0,-1,4)=="输入未同步");

    auto a=heat(100,100,200,1600,5);
    assert(a.capacity==9 && a.seconds==45);
    assert(heat(0,0,100,800,8).seconds==40 && heat(100,99,100,0,1).seconds==1);
    assert(heat(0,0,0,0,64).capacity==-1 && heat(50,101,100,100,1).capacity==-1);
    assert(isSolidStop("obsidian") && isSolidStop("repeating_command_block") && !isSolidStop("stone"));
    assert(limit({64,1,0,12,3,0,0,0,0},0)==1 && limit({64,1,0,12,3,0,0,0,0},2)==3);
    assert(limit({},0)==0 && limit({64,1,0,12,3,0,0,0,0},511)==0);

    assert(compare(-1,2,3,4)=="输入未同步" && compare(false,2,17,3)=="输入未同步");
    auto& readings=observed<Pulse,4>();
    readings[0].update(3,true);
    assert(readings[0].initialized);
    std::thread hud{[](){peek::extra::clearSignalCaches();}};
    hud.join();
    auto& cleared=observed<Pulse,4>();
    assert(!cleared[0].initialized);
    Pulse pulse;
    assert(pulse.update(50,true)==-1 && pulse.update(51,true)==-1 && pulse.update(52,false)==-1);
    assert(pulse.update(53,true)==0 && pulse.update(54,true)==0 && pulse.update(63,false)==0);
    assert(pulse.update(73,false)==1 && pulse.update(74,true)==0 && pulse.update(110,true)==-1);
    assert(pulse.update(5,false)==-1 && pulse.update(8,true)==0 && pulse.update(1,true)==-1);

    peek::ExtraData e;
    Step start{-4,64,-2};
    path(start,e,[](Step p)->Hop{
        if(p.x==-4)return {Hop::Hopper,5};
        if(p.y==64)return {Hop::Hopper,0,true};
        return {Hop::Container};
    });
    assert(e.lines[0].text=="路线 2 · 到达容器" && e.marks.size()==3 && e.marks.back().y==63);
    assert(e.marks[1].rgb==0xff903b && e.marks[2].rgb==0x7fff86);
    e={};path(start,e,[](Step p)->Hop{return {Hop::Hopper,p.x==-4?5:4};});
    assert(e.lines[0].text=="漏斗环路 2" && e.marks.size()==3 && e.marks.back().x==-4);
    e={};int reads=0;path(start,e,[&](Step)->Hop{++reads;return {Hop::Hopper,5};});
    assert(reads==31 && e.marks.size()==31 && e.lines[0].text=="路线 31 · 已达追踪上限");
    e={};path(start,e,[](Step)->Hop{return {};});assert(e.marks.empty() && e.lines[0].text.ends_with("出口未加载"));
    e={};path(start,e,[](Step)->Hop{return {Hop::Hopper,1};});assert(e.lines[0].text.ends_with("出口未同步"));
    e={};path(start,e,[](Step)->Hop{return {Hop::Blocked};});assert(e.marks[0].rgb==0xff5147);

    using peek::extra::translateSignals;
    using enum peek::loc::Lang;
    assert(translateSignals("检测 北 · 输出 南",English)=="Detect North · Output South");
    assert(translateSignals("路线 3 · 出口未加载",English)=="Hopper path 3 · Output unloaded");
    assert(translateSignals("通电段 4 · 东/西 断电",English)=="Powered rails 4 · East/West Off");
    assert(translateSignals("上次配方 iron_ingot",English)=="Previous recipe iron_ingot");
    assert(translateSignals("距上次触发 7s",English)=="Since pulse 7s");
    assert(translateSignals("漏斗环路 4",Chinese)=="漏斗环路 4");
    for(auto lang:{English,Japanese,Korean,Vietnamese}){
        auto s=translateSignals("缺少 iron_ingot ×2",lang);
        assert(s.ends_with(" iron_ingot ×2") && !s.starts_with("缺少"));
    }
    std::cout<<"signals52: paths, rails, observer, piston, crafter, furnace, comparator and languages OK\n";
}
