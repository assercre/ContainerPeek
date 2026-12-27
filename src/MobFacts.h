#pragma once
#include <string_view>
#include <algorithm>
#include <cstdint>

namespace peek::livestock {
// Only scalar observations and static labels cross the boundary to the HUD.
struct Facts {
    std::string_view primary{},hint{},exposure{},retention{};
    int remaining=-1;
    bool trusting=false,egg=false,laying=false;
    std::string_view spawn{},spawn2{},reason2{},reason3{};
    bool operator==(Facts const&)const=default;
};
inline constexpr std::string_view persistence(bool saved,bool despawns,bool instant){
    if(instant)return "正在移除";
    if(saved)return "不会自然刷掉";
    return despawns?"远离后可能刷掉":"无自然刷掉规则";
}
inline bool isPersistence(std::string_view s){
    return s=="不会自然刷掉" || s=="远离后可能刷掉" || s=="无自然刷掉规则" || s=="正在移除";
}
// Tagged owner observations are auxiliary data, never food or equipment.
inline bool statusOnly(std::string_view s){
    return isPersistence(s) || s=="未绑定树心" || s=="商人计时到期" || s=="商品已售罄" ||
           s=="商人牵引中" || s=="其他牵引" || s=="已脱绳";
}
inline bool specialRetention(std::string_view id){
    return id=="creaking" || id=="warden" || id=="wandering_trader" || id=="trader_llama";
}
enum class Binding { Unknown, Linked, Independent };
inline Facts creakingFacts(Binding link,bool named,bool crumbling){
    Facts f;
    if(crumbling){f.primary="正在崩解";f.retention="正在移除";return f;}
    if(link==Binding::Independent){
        f.primary="未绑定树心";
        f.retention="天亮不会消失";
        f.hint="可被正常攻击";
    }else if(link==Binding::Linked){
        f.primary="已绑定树心";
        f.retention="树心被破坏";
        if(named)f.hint="已命名 · 天亮保留";
        else {f.reason2="天亮";f.reason3="离树心超过 34 格";}
    }else{
        f.primary="未确认树心";
        f.retention="消失条件待确认";
    }
    return f;
}
inline Facts wardenFacts(bool named,bool digging,bool emerging,bool roaring,bool sniffing,bool angry){
    Facts f;
    f.primary=digging?"正在钻地":emerging?"正在钻出地面":roaring?"正在咆哮":sniffing?"正在嗅探":
              angry?"已激怒":"正在感知周围";
    f.retention=digging?"正在移除":named?"已命名 · 不会钻地消失":"平静且无干扰 60 秒后钻地";
    return f;
}
inline Facts traderFacts(bool expired,bool soldOut){
    Facts f;
    f.primary=expired?"行商时间已到":soldOut?"商品已售罄":"行商时间 40 或 60 分钟";
    f.retention="最近玩家超过 24 格才会离开";
    if(!expired && !soldOut)f.hint="时间到或售罄后准备离开";
    return f;
}
enum class Lead { Unknown, Trader, Other, Loose };
inline std::string_view llamaRetention(Lead lead,std::string_view basic){
    // A merchant's removal can take its children with it, overriding
    // the persistent flag on its leashed llamas. Never infer ownership
    // from the trader_llama species alone.
    switch(lead){
    case Lead::Trader:return "商人牵着 · 会随商人离开";
    case Lead::Unknown:return "商人牵着时会一同离开";
    case Lead::Other:return "已换牵绳 · 不跟商人离开";
    case Lead::Loose:return basic=="远离后可能刷掉"?"已脱绳 · 远离后可能刷掉":"已脱绳 · 不跟商人离开";
    }
    return basic;
}
// The hit box does not pulse with the jump animation. Vanilla slimes and
// magma cubes have widths .52, 1.04 and 2.08. Count generations, not offspring.
inline Facts splitStage(float width){
    if(!(width>0))return {"大小未同步"};
    if(width<.78f)return {"小型 · 不可分裂"};
    if(width<1.56f)return {"中型 · 还能分裂 1 次"};
    return {"大型 · 还能分裂 2 次"};
}
inline Facts snow(float temperature,bool fireResistant,bool open,bool inWater,bool wet){
    Facts f;
    f.primary=temperature>1.f?(fireResistant?"高温 · 抗火保护中":"此地太热，无法生存"):"温度适宜";
    f.hint=open?"头顶无遮挡":"头顶有遮挡 · 可挡雨";
    f.exposure=inWater?"正在接触水":wet?"正在淋雨":"没有淋雨";
    return f;
}
inline int duplicateSeconds(uint64_t end,uint64_t now){
    if(end<=now)return 0;
    auto d=end-now;
    if(d>20*3600)return -1;
    return int((d+19)/20);
}
inline int repairCost(int hp,int maximum){
    if(maximum<=0 || hp<0)return 0;
    return (std::max(0,maximum-hp)+24)/25;
}
inline bool waterMob(std::string_view id){
    return id=="cod" || id=="salmon" || id=="pufferfish" || id=="tropicalfish" ||
           id=="tropical_fish" || id=="squid" || id=="glow_squid";
}
inline Facts aquatic(std::string_view id,bool water,int variant){
    Facts f;
    f.primary=water?"在水中":"离水了，快放回水里";
    if(id=="pufferfish")
        f.hint=variant==2?"完全膨胀":variant==1?"半膨胀":"未膨胀";
    else if(id=="glow_squid")f.hint="掉落荧光墨囊";
    else if(id=="squid")f.hint="掉落墨囊";
    else f.hint="可用水桶捕捉";
    return f;
}
inline Facts iron(int hp,int maximum){
    Facts f;
    auto cost=repairCost(hp,maximum);
    f.primary=cost?"需要修复":"无需修复";
    f.hint=cost==1?"铁锭 × 1":cost==2?"铁锭 × 2":cost==3?"铁锭 × 3":cost==4?"铁锭 × 4":"铁锭可修复";
    return f;
}
inline std::string_view oxidation(std::string_view value){
    if(value=="unoxidized")return "未氧化";
    if(value=="exposed")return "斑驳";
    if(value=="weathered")return "锈蚀";
    if(value=="oxidized")return "已氧化";
    return "可整理物品";
}
inline std::string_view parrotColor(int v){
    static constexpr std::string_view colors[]={"红色羽毛","蓝色羽毛","绿色羽毛","青色羽毛","灰色羽毛"};
    return v>=0 && v<5?colors[v]:"用种子驯服";
}
inline std::string_view frogType(int v){
    return v==1?"寒带蛙":v==2?"暖带蛙":v==0?"温带蛙":"";
}
}
