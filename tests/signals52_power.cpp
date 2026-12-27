// Bounded analog samples travel independently of trigger bits, charge
// bars and inventory comparator values. No game or server process needed.
#include "../src/DevicePanel.h"
#include "../src/ExtraWire.h"
#include "../src/Localize.h"
#include <cassert>
#include <iostream>
using namespace peek;

int main(){
    using namespace machines;
    using enum loc::Lang;
    auto absent=[](std::string_view){return -1;};
    auto yes=[](std::string_view){return 1;};
    auto no=[](std::string_view){return 0;};
    Target t{0,2,64,-1};
    for(auto id:{"lever","stone_button","oak_button","redstone_torch","unlit_redstone_torch",
                 "detector_rail","observer","redstone_block","daylight_detector","daylight_detector_inverted",
                 "stone_pressure_plate","light_weighted_pressure_plate","heavy_weighted_pressure_plate"}){
        assert(connector(id)==Connector::Output);
        auto local=electric(id,-1,absent);
        assert(local.power.value==-1 && local.power.line=="输出未同步");
        assert(!local.summary.empty() && !local.icon.empty());
        for(int strength=0;strength<=15;strength++){
            auto world=electric(id,strength,absent);
            Preview p{t};p.machine=world;p.extra.signal=world.power.value;
            auto bytes=wire52::pack(p,nullptr,1,false);
            assert(!bytes.empty() && uint8_t(bytes.front())==wire52::only);
            wire52::Receiver rx;
            auto remote=rx.read(bytes,false,1);
            assert(remote && remote->extra.signal==strength && remote->machine.summary.empty());
            remote->machine=local;mergeSignal(remote->machine,remote->extra.signal);
            assert(remote->machine.power.value==strength);
            auto rows=device::rows(remote->machine);
            auto material=controls::find(id);
            assert(rows.count==(material<controls::count?3:2) && rows.lines[1].text=="输出 "+std::to_string(strength)+"/15");
            if(material<controls::count)assert(rows.lines[2].text==controls::variants[material].timing());
        }
    }
    assert(electric("lever",-1,yes).power.value==-1);
    assert(electric("lever",-1,no).power.value==-1);
    assert(electric("redstone_torch",-1,yes).power.value==-1);
    assert(electric("detector_rail",-1,yes).power.value==-1);
    for(bool show:{false,true}){
        auto m=electric("detector_rail",13,yes);
        auto r=device::rows(m,device::Flow::Unknown,show);
        assert(r.count==1+int(show) && r.lines[0].text=="检测到矿车");
        assert(device::rows(electric("lever",15,yes),device::Flow::Unknown,show).count==2);
    }
    assert(electric("observer",-1,yes).power.value==-1);
    assert(electric("lever",16,yes).power.value==-1);
    assert(electric("redstone_torch",15,absent).summary=="已点亮");
    assert(electric("unlit_redstone_torch",0,absent).summary=="已熄灭");
    assert(electric("unknown",-1,yes).summary.empty());
    auto daylight=[](std::string_view s){assert(s=="redstone_signal");return 6;};
    auto day=electric("daylight_detector",-1,daylight);
    auto night=electric("daylight_detector_inverted",-1,daylight);
    assert(day.summary=="日光模式" && night.summary=="反向模式");
    assert(day.power.value==6 && night.power.value==6);
    static_assert(controls::count==32 && controls::plates==15);
    for(auto const& item:controls::variants){
        auto m=electric(item.id,-1,yes);
        auto v=controls::find(item.id);
        int ticks=item.plate()?(item.id.find("weighted")!=std::string_view::npos?10:20):
            (item.id=="stone_button" || item.id=="polished_blackstone_button"?20:30);
        assert(v<controls::count && item.ticks==ticks && m.detail==item.timing());
        for(auto language:{Chinese,English,Japanese,Korean,Vietnamese}){
            assert(!item.name.get(language).empty());
            assert(!loc::word(m.title,language).empty());
            if(language!=Chinese)assert(loc::word(m.title,language)!=m.title && loc::word(m.detail,language)!=m.detail);
        }
    }
    assert(controls::find("minecraft:oak_button")==controls::find("wooden_button"));
    auto weighted=electric("heavy_weighted_pressure_plate",-1,daylight);
    assert(weighted.power.value==6 && weighted.power.active==1);
    for(auto id:{"piston","sticky_piston","redstone_lamp","lit_redstone_lamp","dropper","dispenser"}){
        auto m=electric(id,7,yes);
        assert(m.power.side==Connector::Input && m.power.line=="输入 7/15");
        assert(device::rows(m).count==2);
        auto n=electric(id,-1,yes);
        assert(n.power.line=="输入未同步" && n.power.value==-1);
    }
    // The lamp can stay lit briefly with zero input. A dropper can remain
    // triggered without output items. Preserve both observations.
    assert(electric("lit_redstone_lamp",0,yes).summary=="已点亮");
    for(auto id:{"dispenser","dropper"}){
        Preview p{t};p.slots.resize(9);p.slots[0]={"minecraft:stone",64};
        p.machine=electric(id,12,yes);p.extra.signal=12;
        assert(p.machine.summary=="已激活");
        auto legacy=decode(encode(p,true,true,true),true);
        assert(legacy && legacy->slots==p.slots && legacy->machine.summary.empty());
        auto bytes=wire52::pack(p,nullptr,1,false);
        wire52::Receiver rx;
        auto next=rx.read(bytes,false,1);
        assert(next && next->extra.signal==12 && next->slots==p.slots);
        auto enriched=powered(electric(id,-1,yes),next->extra.signal);
        assert(enriched==p.machine);
        auto q=p;q.extra.signal=2;q.machine=electric(id,2,no);
        auto patch=wire52::pack(q,&p,2,false);
        assert(uint8_t(patch.front())==wire52::patch);
        next=rx.read(patch,false,1);
        assert(next && next->extra.signal==2 && next->slots==p.slots);
    }
    for(auto m:{crafter(1,0,16),hopper(1,0,0),repeater(2,true,0)}){
        int slots=m.readout.kind==Meter::Craft?9:m.readout.kind==Meter::Transfer?5:0;
        Preview p{t};p.slots.resize(slots);
        p.machine=powered(m,8);p.extra.signal=8;
        auto rows=device::rows(p.machine);
        assert(rows.count==3 && rows.lines[1].text.ends_with("8/15"));
        wire52::Receiver rx;
        auto remote=rx.read(wire52::pack(p,nullptr,1,false),false,1);
        assert(remote && remote->machine==p.machine);
        auto legacy=decode(encode(p,true,true,true),true);
        assert(legacy && legacy->machine==m);
    }
    for(auto lang:{English,Japanese,Korean,Vietnamese}){
        assert(loc::text("输入 3/15",lang).ends_with("3/15"));
        assert(loc::text("输入未同步",lang)!="输入未同步");
        assert(loc::text("输出未同步",lang)!="输出未同步");
        assert(loc::text("反向模式",lang)!="反向模式");
    }
    std::cout<<"power: 208 source frames, 6 consumer types, aliases, states, meter snapshots, legacy, sparse updates and 5 languages passed\n";
}
