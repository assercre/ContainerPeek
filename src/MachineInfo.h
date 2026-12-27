#pragma once
#include <algorithm>
#include "ControlMaterials.h"
#include <array>
#include <optional>
#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
namespace peek {
// Local readouts are transient. No container references, persistent ids or
// additional fields are sent through the legacy preview protocol.
enum class Meter : uint8_t { Idle, Heat, Potion, Breed, Craft, Spawn, Bees, Transfer, Dust, Repeat, Compare, Cart, Rail };
struct Readout {
    Meter kind{};
    std::array<int32_t,4> values{};
    std::string species{};
    bool operator==(Readout const&)const=default;
};
// Owner-only magnitude and a replicated block state are independent. A
// missing circuit is never promoted to 0 or 15 from an on/off bit.
enum class Connector : uint8_t { None,Input,Output };
struct Power {
    Connector side{};
    int value=-1,active=-1;
    std::string line;
    bool operator==(Power const&)const=default;
};
struct MachineInfo {
    std::string title,icon,summary,detail;
    uint64_t disabled{};
    Readout readout{};
    Power power{};
    bool operator==(MachineInfo const&)const=default;
};
namespace machines {
inline constexpr int measured(int strength){return strength>=0 && strength<=15?strength:-1;}
inline constexpr int stateBit(int bit){return bit==0 || bit==1?bit:-1;}
inline constexpr Connector connector(std::string_view id){
    if(id=="dropper" || id=="dispenser" || id=="crafter" || id=="hopper" ||
       id=="redstone_lamp" || id=="lit_redstone_lamp" || id=="piston" || id=="sticky_piston")
        return Connector::Input;
    if(id=="lever" || id=="daylight_detector" || id=="daylight_detector_inverted" ||
       id=="redstone_torch" || id=="unlit_redstone_torch" || id=="redstone_block" ||
       id=="observer" || id=="detector_rail" || id=="unpowered_repeater" || id=="powered_repeater" ||
       id.ends_with("_button") || id.ends_with("_pressure_plate"))return Connector::Output;
    return Connector::None;
}
// wire52 already carries a bounded analog sample. Legacy frames retain
// their original meters, which do not describe a device's input strength.
inline void mergeSignal(MachineInfo& m,int strength){
    auto& p=m.power;
    auto kind=m.readout.kind;
    if(kind==Meter::Transfer || kind==Meter::Craft)p.side=Connector::Input;
    if(kind==Meter::Repeat)p.side=Connector::Output;
    if(p.side==Connector::None)return;
    int value=measured(strength);
    if(value<0 && p.value>=0)return; // locally synchronized analog field
    p.value=value;
    bool input=p.side==Connector::Input;
    if(value<0)p.line=input?"输入未同步":"输出未同步";
    else p.line=std::string(input?"输入 ":"输出 ")+std::to_string(value)+"/15";
    if(kind==Meter::Repeat)
        p.line=std::string(m.readout.values[1]?"已通电 · ":"未通电 · ")+p.line;
    if(m.icon=="minecraft:piston" || m.icon=="minecraft:sticky_piston"){
        p.active=value<0?-1:int(value>0);
        m.summary=p.active<0?"状态未同步":p.active?"已激活":"未激活";
    }
}
inline MachineInfo powered(MachineInfo m,int strength){
    if(!m.summary.empty())mergeSignal(m,strength);
    return m;
}
template<class Field>
inline MachineInfo electric(std::string_view id,int strength,Field field){
    auto side=connector(id);
    if(side==Connector::None)return {};
    MachineInfo m;
    m.power.side=side;
    m.icon="minecraft:"+std::string(id);
    auto state=[&](std::string_view title,int bit,char const* on,char const* off){
        m.title=title;m.power.active=stateBit(bit);
        m.summary=m.power.active<0?"状态未同步":m.power.active?on:off;
    };
    if(id=="lever")state("拉杆",field("open_bit"),"开启","关闭");
    else if(id=="daylight_detector" || id=="daylight_detector_inverted"){
        if(strength<0)strength=measured(field("redstone_signal"));
        m.title="阳光传感器";m.icon="minecraft:daylight_detector";
        m.summary=id=="daylight_detector_inverted"?"反向模式":"日光模式";
        m.power.active=strength<0?-1:int(strength>0);
    }else if(id=="redstone_torch" || id=="unlit_redstone_torch"){
        state("红石火把",id=="redstone_torch","已点亮","已熄灭");
        m.icon="minecraft:redstone_torch";
    }else if(id=="redstone_lamp" || id=="lit_redstone_lamp"){
        state("红石灯",id=="lit_redstone_lamp","已点亮","已熄灭");
        m.icon="minecraft:redstone_lamp";
    }else if(id=="dispenser" || id=="dropper")
        state(id=="dropper"?"投掷器":"发射器",field("triggered_bit"),"已激活","未激活");
    else if(id=="detector_rail")state("探测铁轨",field("rail_data_bit"),"检测到矿车","无矿车");
    else if(id=="observer")state("侦测器",field("powered_bit"),"已触发","未触发");
    else if(id=="piston" || id=="sticky_piston")
        state(id=="piston"?"活塞":"黏性活塞",-1,"已激活","未激活");
    else if(id=="redstone_block")state("红石块",1,"持续供电","状态未同步");
    else if(id.ends_with("_button"))state("按钮",field("button_pressed_bit"),"已按下","已松开");
    else if(id.ends_with("_pressure_plate")){
        auto n=measured(field("redstone_signal"));
        if(strength<0)strength=n;
        state("压力板",n<0?-1:int(n>0),"已压下","已弹起");
    }else return {};
    if(auto v=controls::find(id);v<controls::count){
        auto const& part=controls::variants[v];
        m.title=std::string(part.name.zh)+(part.plate()?(part.ticks==10?"":"压力板"):"按钮");
        m.detail=part.timing();
    }
    return powered(std::move(m),strength);
}
inline MachineInfo workbench(){
    return {"工作台","minecraft:crafting_table","合成网格 3 × 3",{}};
}
inline std::string ticks(int t){
    t=std::max(t,0);
    if(t<200){
        auto sub=t%20*5;
        return std::to_string(t/20)+(sub?(sub<10?".0":".")+std::to_string(sub/(sub%10?1:10)):"")+" 秒";
    }
    int sec=t/20+(t%20!=0);
    return std::to_string(sec/60)+(sec%60<10?":0":":")+std::to_string(sec%60);
}
inline std::string species(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    constexpr std::pair<std::string_view,std::string_view> known[]={
        {"zombie","僵尸"},{"skeleton","骷髅"},{"spider","蜘蛛"},{"cave_spider","洞穴蜘蛛"},
        {"silverfish","蠹虫"},{"blaze","烈焰人"},{"magma_cube","岩浆怪"},{"pig","猪"},{"cow","牛"},
        {"creeper","苦力怕"},{"witch","女巫"},{"drowned","溺尸"},{"slime","史莱姆"},
        {"enderman","末影人"},{"wither_skeleton","凋灵骷髅"},{"zombie_pigman","僵尸猪灵"},
        {"zombified_piglin","僵尸猪灵"},{"breeze","旋风人"},{"stray","流浪者"},{"husk","尸壳"}
    };
    for(auto [name,label]:known)if(id==name)return std::string(label);
    if(id.empty() || id.size()>64 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_:.-/")!=id.npos)return {};
    return std::string(id);
}
inline MachineInfo furnace(int lit,int total,int progress,int interval){
    MachineInfo m;
    m.readout={Meter::Heat,{lit,total,progress,interval}};
    auto r=std::clamp(lit,0,std::max(0,total));
    m.summary=r?"燃烧剩余 "+ticks(r):"未燃烧";
    if(interval>0 && progress>=0 && progress<=interval){
        m.detail="烧制 "+std::to_string(int64_t(progress)*100/interval)+"%";
        if(r && progress)m.detail+=" · 剩 "+ticks(interval-progress);
    }
    return m;
}
inline MachineInfo brew(int time,int fuel,int capacity){
    MachineInfo m;
    m.readout={Meter::Potion,{time,fuel,capacity}};
    if(time>0 && time<=400)
        m.summary="酿造 "+std::to_string((400-time)/4)+"% · 剩 "+ticks(time);
    else if(time==0)m.summary="未酿造";
    if(fuel>=0)m.detail="燃料 "+std::to_string(fuel)+(capacity>0 && fuel<=capacity?"/"+std::to_string(capacity):"")+" 次";
    return m;
}
inline void breed(MachineInfo& m,int love,int cooldown,int total){
    // The owning world has confirmed an adult with a breedable component.
    // An elapsed counter may be negative after restoration, while the
    // configured duration may be shorter than a saved, still-running timer.
    // Missing components never enter this function.
    love=std::max(0,love);cooldown=std::max(0,cooldown);
    m.readout={Meter::Breed,{love,cooldown,std::max(0,total)}};
    if(love>0)m.summary="求偶剩余 "+ticks(love);
    else if(cooldown>0)m.summary="繁殖冷却 "+ticks(cooldown);
    else m.summary="可繁殖";
}
inline MachineInfo crafter(int signal,int working,int mask){
    MachineInfo m{"合成器","minecraft:crafter"};
    m.readout={Meter::Craft,{signal,working,mask}};
    if(working==1)m.summary="合成中";
    else if(signal==0 || signal==1)m.summary=signal?"已激活":"待机";
    if(mask>=0 && mask<=511){
        m.disabled=uint64_t(mask);
        auto line="禁用 "+std::to_string(std::popcount(m.disabled))+"/9 格";
        if(m.summary.empty())m.summary=line;else m.detail=line;
    }
    return m;
}
inline MachineInfo spawner(std::string_view id,int delay,bool active){
    MachineInfo m{"刷怪笼","minecraft:mob_spawner"};
    auto name=species(id);
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    m.readout={Meter::Spawn,{delay,active},name.empty()?std::string{}:std::string(id)};
    if(!name.empty())m.summary="生物 "+name;
    if(delay>=0){
        auto line=std::string(active?"下次尝试 ":"暂停计时 ")+ticks(delay);
        if(m.summary.empty())m.summary=line;else m.detail=line;
    }
    return m;
}
inline MachineInfo hive(bool nest,int honey,int bees){
    MachineInfo m{nest?"蜂巢":"蜂箱",nest?"minecraft:bee_nest":"minecraft:beehive"};
    m.readout={Meter::Bees,{nest,honey,bees}};
    if(honey>=0 && honey<=5)m.summary="蜂蜜 "+std::to_string(honey)+"/5"+(honey==5?" · 可采收":"");
    if(bees>=0){
        auto line="巢内 "+std::to_string(bees)+" 只";
        if(m.summary.empty())m.summary=line;else m.detail=line;
    }
    return m;
}
inline MachineInfo hopper(int locked,int cooldown,int move){
    MachineInfo m{"漏斗","minecraft:hopper"};
    m.readout={Meter::Transfer,{locked,cooldown,move}};
    if(locked==0 || locked==1)m.summary=locked?"已锁定":"未锁定";
    if(cooldown>=0 || move>=0){
        std::string line="无冷却";
        if(cooldown>0 || move>0){
            line="收取 "+std::to_string(std::max(0,cooldown))+" · 传输 "+std::to_string(std::max(0,move))+" 刻";
        }
        if(m.summary.empty())m.summary=line;else m.detail=line;
    }
    return m;
}
inline MachineInfo hopperCart(bool locked){
    MachineInfo m{"漏斗矿车","minecraft:hopper_minecart",locked?"已锁定":"未锁定"};
    m.readout={Meter::Cart,{int(locked)}};
    return m;
}
inline MachineInfo rail(bool activator,int powered,int strength){
    if(powered!=0 && powered!=1)return {};
    if(!powered)strength=0;
    else if(strength<=0 || strength>15)strength=-1;
    MachineInfo m{activator?"激活铁轨":"动力铁轨",activator?"minecraft:activator_rail":"minecraft:golden_rail",
                  powered?"已通电":"未通电"};
    if(strength>=0)m.detail="信号 "+std::to_string(strength)+"/15";
    m.readout={Meter::Rail,{int(activator),powered,strength}};
    return m;
}
inline MachineInfo wire(int signal){
    if(signal<0 || signal>15)return {};
    return {"红石粉","minecraft:redstone","信号 "+std::to_string(signal)+"/15",{},0,{Meter::Dust,{signal}}};
}
inline MachineInfo repeater(int delay,bool powered,int locked){
    if(delay<0 || delay>3)return {};
    MachineInfo m{"中继器","minecraft:repeater","延迟 "+std::to_string(delay+1)+" 红石刻"};
    m.readout={Meter::Repeat,{delay,powered,locked}};
    m.detail=powered?"已通电":"未通电";
    if(locked>=0)m.detail+=locked?" · 已锁定":" · 未锁定";
    return m;
}
inline MachineInfo comparator(int subtract,int out,int rear,int side){
    MachineInfo m{"比较器","minecraft:comparator"};
    m.readout={Meter::Compare,{subtract,out,rear,side}};
    if(subtract==0 || subtract==1)m.summary=subtract?"减法模式":"比较模式";
    if(out>=0 && out<=15){
        if(!m.summary.empty())m.summary+=" · ";
        m.summary+="输出 "+std::to_string(out);
    }
    if(rear>=0 && rear<=15 && side>=0 && side<=15)
        m.detail="后端 "+std::to_string(rear)+" · 侧端 "+std::to_string(side);
    return m;
}
}
}
