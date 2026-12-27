#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace peek {
enum class InfoKind : uint8_t { Compost=1, Cauldron=2, Beacon=3, Note=4, Plant=5, Animal=6 };
enum class Liquid : uint8_t { Empty, Water, Lava, Snow, Dye, Potion, Splash, Lingering };
struct BlockInfo {
    InfoKind kind{};
    uint8_t level{},a{},b{}; // liquid + potion id, or primary + secondary
    uint32_t color{}; // RGB on the wire, countdown seconds for local animal cards
    uint16_t columnHeight{}; // Local plant HUD only, independent of growth progress.
    bool operator==(BlockInfo const&) const = default;
    // Growth cards are local only. valid() deliberately rejects them on the wire.
    bool plant() const {return kind==InfoKind::Plant;}
    bool animal() const {return kind==InfoKind::Animal;}
    bool note() const {return kind==InfoKind::Note;}
    bool beacon() const {return kind==InfoKind::Beacon;}
    bool potion() const {
        return kind==InfoKind::Cauldron && a>=uint8_t(Liquid::Potion) && a<=uint8_t(Liquid::Lingering);
    }
    bool valid(size_t slots) const {
        if(columnHeight)return false;
        if(kind==InfoKind::Beacon) return slots==1 && level<=4 && !color;
        if(slots!=0) return false;
        if(note()) return level<=24 && a<=26 && !b && !color;
        if(kind==InfoKind::Compost) return level<=8 && !a && !b && !color;
        if(kind!=InfoKind::Cauldron || level>6 || (level==0)!=(a==0) || a>uint8_t(Liquid::Lingering)) return false;
        if(a!=uint8_t(Liquid::Dye) && color) return false;
        return color<=0xffffff && (potion() ? b>0 && b<64 : b==0);
    }
};
inline BlockInfo cauldron(int fill,std::string_view fluid,int id,int type,bool dye,unsigned rgb) {
    BlockInfo s{InfoKind::Cauldron,uint8_t(std::clamp(fill,0,6))};
    if(!s.level) return s;
    auto liquid=Liquid::Water;
    if(fluid=="lava") liquid=Liquid::Lava;
    else if(fluid=="powder_snow" || fluid=="powdered_snow") liquid=Liquid::Snow;
    else if(id>0 && id<64) {
        liquid=type==2?Liquid::Lingering:type==1?Liquid::Splash:Liquid::Potion;
        s.b=uint8_t(id);
    } else if(dye) {liquid=Liquid::Dye;s.color=rgb&0xffffff;}
    s.a=uint8_t(liquid);
    return s;
}
inline BlockInfo beaconInfo(int level,int primary,int secondary) {
    auto effect=[](int v){return uint8_t(v>0 && v<256?v:0);};
    return {InfoKind::Beacon,uint8_t(std::clamp(level,0,4)),effect(primary),effect(secondary)};
}
// The tuning index is stored by the game, including when a head overrides
// pitch. Report the pitch class, since instruments use different octaves.
inline std::string noteLabel(unsigned note) {
    static constexpr char const* keys[]={"F#","G","G#","A","A#","B","C","C#","D","D#","E","F"};
    if(note>24)return "未知";
    return std::string(keys[note%12])+"  "+std::to_string(note)+"/24";
}
inline std::string instrumentName(unsigned code) {
    static constexpr char const* instruments[]={
        "竖琴","底鼓","小军鼓","踩镲","贝斯","长笛","铃铛","吉他","管钟","木琴","铁木琴","牛铃",
        "迪吉里杜管","芯片音","班卓琴","扣弦","小号","斑驳小号","锈蚀小号","氧化小号",
        "僵尸头颅","骷髅头颅","苦力怕头颅","末影龙头","凋灵骷髅头颅","猪灵头颅","无法发声"
    };
    return code<std::size(instruments)?instruments[code]:"未知";
}
inline std::string effectName(unsigned id) {
    switch(id) {
        case 0:return "未选择";
        case 1:return "速度";
        case 3:return "急迫";
        case 5:return "力量";
        case 8:return "跳跃提升";
        case 10:return "生命恢复";
        case 11:return "抗性提升";
        default:return "效果 #"+std::to_string(id);
    }
}
inline std::string beaconLine(BlockInfo s,bool secondary) {
    auto id=secondary?s.b:s.a;
    bool upgrade=s.a && s.a==s.b;
    if(secondary && upgrade) return s.level==4?"主效果已增强":"增强未激活";
    auto value=effectName(id);
    if(!id) return value;
    int required=secondary?4:id==5?3:(id==8 || id==11)?2:1;
    if(s.level<required) return value+"（未激活）";
    return value+(upgrade && s.level==4?" II":" I");
}
inline std::string_view bottleId(BlockInfo s) {
    return s.a==uint8_t(Liquid::Splash)?"minecraft:splash_potion":
           s.a==uint8_t(Liquid::Lingering)?"minecraft:lingering_potion":"minecraft:potion";
}
enum class PlantStage:uint8_t { Crop,Stem,Berries,Segment,Tree,Vine,Propagule,
    Height,Limit,Kelp,KelpSurface,KelpBlocked,Pumpkin,PumpkinFruit,PumpkinDark,
    PumpkinSpace,PumpkinPaused,PumpkinMissing };
inline bool pumpkinCard(BlockInfo const& s){
    return s.plant() && s.b>=uint8_t(PlantStage::Pumpkin) && s.b<=uint8_t(PlantStage::PumpkinMissing);
}
inline std::string fruitLine(BlockInfo const& s){
    switch(PlantStage(s.b)){
    case PlantStage::PumpkinFruit:return "采收后再结果";
    case PlantStage::PumpkinDark:return "光照不足";
    case PlantStage::PumpkinSpace:return "没有结果空位";
    case PlantStage::PumpkinPaused:return "随机刻已暂停";
    case PlantStage::PumpkinMissing:return "暂时无法估算";
    default:break;
    }
    if(s.color<60)return "估算还需 "+std::to_string(s.color)+" 秒";
    return "估算还需 "+std::to_string((s.color+30)/60)+" 分钟";
}
inline BlockInfo animalStage(bool baby,int ticks=0,bool paused=false) {
    // In the owning world Age is negative until the tick of adulthood.
    // Never start a 20-minute clock when the client first sees an animal.
    auto seconds=ticks<0 && ticks>=-20*86400 ? (uint32_t(-ticks)+19)/20:0u;
    return {InfoKind::Animal,uint8_t(baby),uint8_t(baby && paused),0,baby?seconds:0};
}
inline std::string ageLabel(BlockInfo s) {
    if(!s.level)return "繁殖状态未同步";
    if(!s.color)return s.a?"还未成年 · 生长暂停":"还未成年";
    auto seconds=s.color%60;
    return std::string(s.a?"还未成年 · 暂停  ":"还未成年 · 还需  ")+std::to_string(s.color/60)+
            (seconds<10?":0":":")+std::to_string(seconds);
}
inline std::string plantLabel(BlockInfo s) {
    bool full=s.level==s.a;
    switch(PlantStage(s.b)){
    case PlantStage::PumpkinFruit:return "已结果";
    case PlantStage::Pumpkin:case PlantStage::PumpkinDark:case PlantStage::PumpkinSpace:
    case PlantStage::PumpkinPaused:case PlantStage::PumpkinMissing:return full?"等待结果":"茎生长中";
    case PlantStage::Limit:return "到达上限";
    case PlantStage::Height:
    case PlantStage::Kelp:return "生长中";
    case PlantStage::KelpSurface:return "已到水面";
    case PlantStage::KelpBlocked:return "上方受阻";
    case PlantStage::Segment:return full?"已蓄满 · 等待生长":"下一节";
    case PlantStage::Tree:return full?"准备长成":"树苗生长";
    case PlantStage::Berries:return full?"完全成熟":s.level==2?"可以采摘":"生长中";
    case PlantStage::Stem:return full?"茎已成熟":"茎生长中";
    case PlantStage::Vine:return full?"荧光浆果可采摘":"未结果";
    case PlantStage::Propagule:return full?"可以采集":"胎生苗生长中";
    default:return full?"已成熟":"生长中";
    }
}
inline std::string infoName(BlockInfo s) {
    if(s.plant())return plantLabel(s);
    if(s.animal())return ageLabel(s);
    if(s.kind==InfoKind::Compost)
        return s.level==8?"骨粉可收取":s.level==7?"正在熟化":s.level?"堆肥中":"空桶";
    if(s.note())return noteLabel(s.level);
    if(s.beacon()) return s.level?"基座 "+std::to_string(s.level)+"/4":"未激活";
    switch(Liquid(s.a)) {
        case Liquid::Lava:return "熔岩";
        case Liquid::Snow:return "细雪";
        case Liquid::Water:return "水";
        case Liquid::Dye:return "染色水";
        case Liquid::Empty:return "空锅";
        default:return "药水 #"+std::to_string(s.b);
    }
}
inline unsigned meterColor(BlockInfo s) {
    if(s.plant())return s.level==s.a?0xacf067:0x72c666;
    if(s.kind==InfoKind::Compost) return s.level==8?0xc0ef81:0x83c554;
    if(s.a==uint8_t(Liquid::Dye)) return s.color;
    if(s.a==uint8_t(Liquid::Lava)) return 0xff8d28;
    if(s.a==uint8_t(Liquid::Snow)) return 0xeafcff;
    return s.potion()?0xd79bfa:0x69b7fc;
}
}
