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
    struct Port {int id;S name;Step delta;S label;};
    for(auto const& port:std::array<Port,5>{{
        {0,"down",{0,-1,0},"出口 下 (-Y)"},{2,"north",{0,0,-1},"出口 北 (-Z)"},
        {3,"south",{0,0,1},"出口 南 (+Z)"},{4,"west",{-1,0,0},"出口 西 (-X)"},{5,"east",{1,0,0},"出口 东 (+X)"}
    }}){
        for(int d:{hopperOutlet(port.id),hopperOutlet(-1,port.name)}){
            assert(d==port.id && outletLabel(d)==port.label);
            peek::ExtraData walk;
            path(start,walk,[&](Step p)->Hop{return p.x==start.x && p.y==start.y && p.z==start.z?
                Hop{Hop::Hopper,d}:Hop{Hop::Container};});
            assert(walk.marks.size()==2);
            auto to=walk.marks.back();
            assert(to.x==start.x+port.delta.x && to.y==start.y+port.delta.y && to.z==start.z+port.delta.z);
        }
    }
    for(int bad:{-1,1,6,42})assert(hopperOutlet(bad)<0 && outletLabel(bad)=="出口未同步");
    assert(hopperOutlet(-1,"up")<0 && hopperOutlet(-1,"northeast")<0);
    path(start,e,[](Step p)->Hop{
        if(p.x==-4)return p.y==64?Hop{Hop::Hopper,5}:Hop{};
        if(p.y==64)return {Hop::Hopper,0,true};
        return {Hop::Container};
    });
    assert(e.lines[0].text=="路线 2 · 到达容器" && e.marks.size()==3 && e.marks.back().y==63);
    assert(e.marks[1].rgb==0xff903b && e.marks[2].rgb==0x7fff86);
    e={};path(start,e,[](Step p)->Hop{return p.y==64?Hop{Hop::Hopper,p.x==-4?5:4}:Hop{};});
    assert(e.lines[0].text=="漏斗环路 2" && e.marks.size()==3 && e.marks.back().x==-4);
    e={};int reads=0;path(start,e,[&](Step p)->Hop{++reads;return p.y==64?Hop{Hop::Hopper,5}:Hop{};});
    assert(reads==61 && e.marks.size()==31 && e.lines[0].text=="路线 31 · 已达追踪上限");
    e={};path(start,e,[](Step)->Hop{return {};});assert(e.marks.empty() && e.lines[0].text.ends_with("出口未加载"));
    e={};path(start,e,[](Step)->Hop{return {Hop::Hopper,1};});assert(e.lines[0].text.ends_with("出口未同步"));
    e={};path(start,e,[](Step)->Hop{return {Hop::Blocked};});assert(e.marks[0].rgb==0xff5147);

    // Do not suppress a powered hopper's obstruction just because it points into a chest.
    for(auto below:{Hop::Container,Hop::Blocked,Hop::Hopper})for(bool powered:{false,true}){
        e={};
        path(start,e,[&](Step p)->Hop{
            if(p.y==64)return {Hop::Hopper,0,true};
            if(p.y==63)return {below,0,powered};
            return {Hop::Container};
        });
        assert(e.marks.size()>=2 && e.marks[0].rgb==0xff903b);
        assert(pullsFromAbove(e.marks[0],e.marks[1])==(below==Hop::Hopper && !powered));
    }
    // If a side receiver is full, an available lower hopper takes priority.
    for(bool stalled:{false,true}){
        e={};
        path(start,e,[&](Step p)->Hop{
            if(p.x!=start.x)return {Hop::Container};
            if(p.y==64)return {Hop::Hopper,5,false,false,stalled};
            if(p.y==63)return {Hop::Hopper,0};
            return {Hop::Container};
        });
        assert(e.marks.size()==3);
        assert(pullsFromAbove(e.marks[0],e.marks[1]));
    }
    // A horizontal spout faces air, but a lower hopper extracts into storage.
    for(int d:{2,3,4,5})for(bool locked:{false,true}){
        e={};
        path(start,e,[&](Step p)->Hop{
            if(p.x!=start.x || p.z!=start.z)return {Hop::Blocked};
            if(p.y==64)return {Hop::Hopper,d,locked};
            if(p.y==63)return {Hop::Hopper,0};
            return {Hop::Container};
        });
        assert(e.marks.size()==3 && e.marks[1].y==63 && e.marks[2].y==62);
        assert(e.marks[2].rgb==0x7fff86 && e.lines[0].text=="路线 2 · 下方抽取 · 到达容器");
    }
    e={};path(start,e,[](Step p)->Hop{
        if(p.x!=-4)return {Hop::Blocked};
        return {Hop::Hopper,4,p.y==63};
    });
    assert(e.marks[1].y==63 && e.marks[1].rgb==0xff903b && e.lines[0].text.ends_with("下方漏斗已锁定"));
    e={};path(start,e,[](Step p)->Hop{
        if(p.y==64)return {Hop::Hopper,5};
        return {Hop::Blocked};
    });
    assert(e.marks.size()==31);
    using peek::extra::translateSignals;
    assert(translateSignals("路线 2 · 下方抽取 · 到达容器",peek::loc::Lang::English)=="Hopper path 2 · Pull from below · Container reached");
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
