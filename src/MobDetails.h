#pragma once
#include "Breeding.h"
#include "Localize.h"
#include "ToolOptions.h"
#include "VillageInfo.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace peek::livestock {
// Pure value data. No ItemStack, actor, attribute or packet reference escapes
// the owning read; all string views below refer only to literal labels.
struct Wear {
    int left{},total{};
    bool operator==(Wear const&)const=default;
};
struct Details {
    std::string_view condition{},taming{};
    std::array<int,3> stats{-1,-1,-1};
    std::array<Wear,6> wear{};
    bool dash=false,sitting=false;
    int duplicate=-1;
    bool operator==(Details const&)const=default;
};
inline constexpr std::string_view conditionFor(std::string_view id){
    if(id=="zombie")return "条件 · 头部持续浸水后转为溺尸";
    if(id=="husk")return "条件 · 头部持续浸水后转为僵尸";
    if(id=="skeleton")return "条件 · 在细雪中持续受冻";
    if(id=="piglin" || id=="piglin_brute" || id=="hoglin")return "条件 · 离开下界后持续停留";
    if(village::zombie(id))return "净化 · 先施加虚弱，再喂金苹果";
    return {};
}
inline constexpr bool canTame(std::string_view id){
    auto diet=extra::breeding::lookup(id);
    return (diet && diet->tame) || id=="parrot" || id=="mule" || id=="zombie_nautilus";
}
inline int toMilli(float value){
    return std::isfinite(value) && value>=0.f && value<=1000000.f?int(std::round(double(value)*1000.)):-1;
}
inline std::string numberText(int milli){
    std::string value=std::to_string(milli/1000);
    if(int fraction=milli%1000){
        value+="."+std::to_string(1000+fraction).substr(1);
        while(value.back()=='0')value.pop_back();
    }
    return value;
}
// Called only on content or language changes, never per frame.
template<class Label,class Row>
inline void detailRows(Details const& d,loc::Lang lang,Label slotLabel,Row add){
    if(!d.condition.empty())add(10,loc::text(d.condition,lang));
    if(!d.taming.empty()){
        auto value=loc::text(d.taming,lang);
        if(d.sitting)value+=" · "+loc::text("坐下",lang);
        add(26,std::move(value));
    }
    if(d.dash)add(12,loc::text("冲刺冷却中",lang));
    if(d.duplicate>0)add(12,loc::text("复制冷却 ",lang)+std::to_string(d.duplicate)+loc::text(" 秒",lang));
    constexpr std::string_view stats[]={"移动属性","攻击属性","跳跃属性"};
    for(size_t i=0;i<d.stats.size();++i)if(d.stats[i]>=0)
        add(11,loc::text(stats[i],lang)+"  "+numberText(d.stats[i]));
    constexpr std::string_view slots[]={"主手","副手","头部","胸部","腿部","脚部"};
    for(size_t i=0;i<d.wear.size();++i)if(auto v=d.wear[i];v.total)
        add(28,slotLabel(slots[i])+" · "+loc::text("耐久值",lang)+"  "+std::to_string(v.left)+"/"+std::to_string(v.total));
}
} // namespace peek::livestock
