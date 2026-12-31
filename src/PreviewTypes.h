#pragma once
#include "VillageInfo.h"
#include "ControlMaterials.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <string_view>

namespace peek {
namespace types {
enum Group { Storage, Devices, Displays, Status, Crops, Plants, Machinery, Cargo, Friendly, Neutral, Hostile, Count };
inline constexpr std::string_view groups[]{"储物","加工","展示与特殊方块","状态显示","农作物","其他植物","生电装置","载具和装备","友好","中立","敌对"};
struct Entry { Group group; std::string_view id,label; bool observationOnly=false; };
inline constexpr Entry all[]={
    {Storage,"chest","箱子"},{Storage,"trapped_chest","陷阱箱"},{Storage,"double_chest","大箱子"},
    {Storage,"double_trapped_chest","大型陷阱箱"},{Storage,"barrel","木桶"},{Storage,"ender_chest","末影箱"},
    {Storage,"shulker_box","潜影盒"},{Storage,"copper_chest","铜箱"},{Storage,"double_copper_chest","大型铜箱"},
    {Storage,"decorated_pot","饰纹陶罐"},{Storage,"chiseled_bookshelf","錾制书架"},{Storage,"custom","其他容器"},
    {Devices,"furnace","熔炉"},{Devices,"blast_furnace","高炉"},{Devices,"smoker","烟熏炉"},
    {Devices,"brewing_stand","酿造台"},{Machinery,"hopper","漏斗"},{Machinery,"dispenser","发射器"},
    {Machinery,"dropper","投掷器"},{Machinery,"crafter","合成器"},{Devices,"campfire","营火"},
    {Devices,"soul_campfire","灵魂营火"},{Devices,"chemistry_table","化学工作台"},
    {Displays,"frame","物品展示框"},{Displays,"glow_frame","荧光物品展示框"},{Displays,"shelf","展示架"},
    {Displays,"lectern","讲台"},{Displays,"jukebox","唱片机"},{Displays,"flower_pot","花盆"},
    {Displays,"suspicious_sand","可疑的沙子"},{Displays,"suspicious_gravel","可疑的沙砾"},
    {Displays,"noteblock","音符盒"},{Displays,"beacon","信标"},{Devices,"composter","堆肥桶"},{Devices,"cauldron","炼药锅"},
    {Displays,"farmland","耕地"},
    {Status,"last_seen","上次查看"},{Displays,"bed","床"},{Status,"job_site","工作方块认领"},
    {Crops,"wheat","小麦"},{Crops,"carrots","胡萝卜"},{Crops,"potatoes","马铃薯"},{Crops,"beetroot","甜菜根"},
    {Crops,"pumpkin_stem","南瓜茎"},{Crops,"melon_stem","西瓜茎"},{Crops,"nether_wart","下界疣"},
    {Crops,"cocoa","可可果"},{Crops,"sweet_berry_bush","甜浆果丛"},{Crops,"torchflower_crop","火把花"},
    {Crops,"pitcher_crop","瓶子草"},
    {Plants,"reeds","甘蔗"},{Plants,"bamboo","竹子"},{Plants,"kelp","海带"},
    {Plants,"cactus","仙人掌"},{Plants,"cave_vines","洞穴藤蔓"},
    {Plants,"sapling","树苗"},{Plants,"mangrove_propagule","红树胎生苗"},
    {Machinery,"activator_rail","激活铁轨"},{Machinery,"golden_rail","动力铁轨"},
    {Machinery,"redstone_wire","红石粉"},{Machinery,"unpowered_repeater","红石中继器"},
    {Machinery,"unpowered_comparator","红石比较器"},{Displays,"bee_nest","蜂巢"},
    {Machinery,"piston","活塞"},{Machinery,"sticky_piston","黏性活塞"},
    {Machinery,"observer","侦测器"},{Machinery,"detector_rail","探测铁轨"},
    {Displays,"beehive","蜂箱"},{Displays,"mob_spawner","刷怪笼"},
    {Cargo,"chest_minecart","运输矿车"},{Cargo,"hopper_minecart","漏斗矿车"},{Cargo,"chest_boat","运输船"},
    {Cargo,"chest_raft","运输竹筏"},{Cargo,"armor_stand","盔甲架"},{Cargo,"other_actor","其他实体物品"},
    {Friendly,"villager_v2","村民"},{Hostile,"zombie_villager_v2","僵尸村民"},
    {Friendly,"cow","牛"},{Friendly,"sheep","羊"},{Friendly,"pig","猪"},{Friendly,"chicken","鸡"},{Friendly,"mooshroom","哞菇"},
    {Friendly,"horse","马"},{Friendly,"donkey","驴"},{Friendly,"mule","骡"},{Neutral,"llama","羊驼"},
    {Neutral,"goat","山羊"},{Friendly,"rabbit","兔子"},{Friendly,"camel","骆驼"},
    {Neutral,"wolf","狼"},{Friendly,"cat","猫"},{Friendly,"ocelot","豹猫"},{Neutral,"fox","狐狸"},
    {Neutral,"bee","蜜蜂"},{Neutral,"panda","熊猫"},{Neutral,"polar_bear","北极熊"},{Friendly,"armadillo","犰狳"},
    {Friendly,"sniffer","嗅探兽"},{Friendly,"turtle","海龟"},{Friendly,"axolotl","美西螈"},{Neutral,"dolphin","海豚"},
    {Friendly,"strider","炽足兽"},{Hostile,"hoglin","疣猪兽"},{Friendly,"happy_ghast","快乐恶魂"},{Neutral,"nautilus","鹦鹉螺"},
    {Friendly,"tadpole","蝌蚪"},
    {Friendly,"frog","青蛙"},
    {Friendly,"cod","鳕鱼"},
    {Friendly,"salmon","鲑鱼"},
    {Neutral,"pufferfish","河豚"},
    {Friendly,"tropicalfish","热带鱼"},
    {Friendly,"squid","鱿鱼"},
    {Friendly,"glow_squid","发光鱿鱼"},
    {Friendly,"parrot","鹦鹉"},
    {Friendly,"bat","蝙蝠"},
    {Friendly,"allay","悦灵"},
    {Neutral,"iron_golem","铁傀儡"},
    {Friendly,"copper_golem","铜傀儡"},
    {Neutral,"zombie_nautilus","僵尸鹦鹉螺"},
    {Friendly,"snow_golem","雪傀儡"},
    {Hostile,"slime","史莱姆"},
    {Hostile,"magma_cube","岩浆怪"},
    {Hostile,"creaking","嘎枝"},
    {Friendly,"sulfur_cube","硫方怪"},
    {Status,"mob_retention","生物防刷掉提示"},
    {Status,"mob_health","生物血条"},{Hostile,"zombie","僵尸"},{Hostile,"husk","尸壳"},{Hostile,"skeleton","骷髅"},
    {Neutral,"piglin","猪灵"},{Hostile,"piglin_brute","猪灵蛮兵"},
    {Hostile,"warden","监守者"},{Friendly,"wandering_trader","流浪商人"},
    {Devices,"crafting_table","工作台"},
    {Displays,"creaking_heart","嘎枝之心"},{Status,"mob_spawn","生物生成规则"},
    {Hostile,"blaze","烈焰人",true},
    {Hostile,"bogged","沼骸",true},
    {Hostile,"breeze","旋风人",true},
    {Hostile,"cave_spider","洞穴蜘蛛",true},
    {Hostile,"creeper","苦力怕",true},
    {Hostile,"drowned","溺尸",true},
    {Hostile,"elder_guardian","远古守卫者",true},
    {Hostile,"ender_dragon","末影龙",true},
    {Neutral,"enderman","末影人",true},
    {Hostile,"endermite","末影螨",true},
    {Hostile,"evocation_illager","唤魔者",true},
    {Hostile,"ghast","恶魂",true},
    {Hostile,"guardian","守卫者",true},
    {Hostile,"ravager","劫掠兽",true},
    {Neutral,"trader_llama","行商羊驼"},
    {Hostile,"phantom","幻翼",true},
    {Hostile,"pillager","掠夺者",true},
    {Hostile,"shulker","潜影贝",true},
    {Hostile,"silverfish","蠹虫",true},
    {Friendly,"skeleton_horse","骷髅马",true},
    {Hostile,"stray","流浪者",true},
    {Hostile,"spider","蜘蛛",true},
    {Hostile,"vex","恼鬼",true},
    {Hostile,"vindicator","卫道士",true},
    {Hostile,"witch","女巫",true},
    {Hostile,"wither","凋灵",true},
    {Hostile,"wither_skeleton","凋灵骷髅",true},
    {Hostile,"zoglin","僵尸疣猪兽",true},
    {Friendly,"zombie_horse","僵尸马",true},
    {Neutral,"zombie_pigman","僵尸猪灵",true},
    {Hostile,"parched","焦骷髅",true},
    {Hostile,"camel_husk","骆驼尸傀",true},
    {Machinery,"lever","拉杆"},
    {Machinery,"daylight_detector","阳光传感器"},
    {Machinery,"redstone_torch","红石火把"},
    {Machinery,"redstone_lamp","红石灯"},
    {Machinery,"redstone_block","红石块"},
    {Machinery,"button","按钮"},
    {Machinery,"pressure_plate","压力板"},
};
inline constexpr bool cropPlant(Entry const& e){return e.group==Crops && e.id!="farmland";}
// Keep serialized group IDs for existing collapsed-category preferences.
inline constexpr std::string_view groupIds[]{"storage","devices","displays","status","crops","plants","machinery","cargo","barn","wild","more"};
inline constexpr size_t count=std::size(all);
static_assert(std::size(groupIds)==Count);
static_assert(std::size(groups)==Count);
// Store indices into all[] so saved settings and display order stay unchanged.
inline constexpr size_t bucket(std::string_view id){
    uint32_t h=2166136261u;
    for(unsigned char c:id)h=(h^c)*16777619u;
    return h&255u;
}
inline constexpr auto byId=[]{
    static_assert(count<256);
    std::array<uint8_t,256> table{};
    for(size_t i=0;i<count;++i){
        size_t slot=bucket(all[i].id);
        while(table[slot])slot=(slot+1)&255u;
        table[slot]=uint8_t(i+1);
    }
    return table;
}();
inline constexpr size_t lookup(std::string_view key){
    for(size_t slot=bucket(key);byId[slot];slot=(slot+1)&255u){
        auto i=size_t(byId[slot]-1);
        if(all[i].id==key)return i;
    }
    return count;
}
inline std::string_view base(std::string_view id) {
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    return id;
}
// Bedrock 26.60 uses a single chest_boat actor. Keep the bamboo variant
// distinct throughout target filtering, pinning, layout, title and colour.
template<class Entity> inline std::string_view actorDisplayId(Entity const& actor) {
    std::string_view id=actor.getTypeName();
    if((id=="minecraft:chest_boat" || id=="chest_boat") && actor.getVariant()==7)
        return "minecraft:bamboo_chest_raft";
    return id;
}
inline std::string_view key(std::string_view id,bool entity=false,bool large=false){
    id=base(id);
    if(entity){
        if(id.ends_with("chest_boat"))return "chest_boat";
        if(id.ends_with("chest_raft"))return "chest_raft";
        if(id=="villager")return "villager_v2";
        if(id=="zombie_villager")return "zombie_villager_v2";
        if(id=="zombified_piglin")return "zombie_pigman";
        if(id=="evoker")return "evocation_illager";
        if(id=="tropical_fish")return "tropicalfish";
        return id;
    }
    if(id.ends_with("copper_chest"))return large?"double_copper_chest":"copper_chest";
    if(large && id=="chest")return "double_chest";
    if(large && id=="trapped_chest")return "double_trapped_chest";
    if(id.ends_with("shulker_box"))return "shulker_box";
    if(id.ends_with("_shelf"))return "shelf";
    if(id.starts_with("lit_"))id.remove_prefix(4);
    if(id.ends_with("_cauldron"))return "cauldron";
    if(village::bed(id))return "bed";
    if(village::onlySite(id))return "job_site";
    if(id.ends_with("_button"))return "button";
    if(id.ends_with("_pressure_plate"))return "pressure_plate";
    if(id=="unlit_redstone_torch")return "redstone_torch";
    if(id=="daylight_detector_inverted")return "daylight_detector";
    if(id=="powered_rail")return "golden_rail";
    if(id=="powered_repeater" || id=="repeater")return "unpowered_repeater";
    if(id=="powered_comparator" || id=="comparator")return "unpowered_comparator";
    if(id=="spawner")return "mob_spawner";
    if(id=="note_block")return "noteblock";
    if(id=="item_frame")return "frame";
    if(id=="glow_item_frame")return "glow_frame";
    if(id=="sugar_cane")return "reeds";
    if(id=="bamboo_sapling")return "bamboo";
    if(id=="kelp_plant")return "kelp";
    if(id=="beetroots")return "beetroot";
    if(id=="torchflower")return "torchflower_crop";
    if(id=="pitcher_plant")return "pitcher_crop";
    if(id.starts_with("cave_vines_"))return "cave_vines";
    if(id.ends_with("_sapling"))return "sapling";
    return id;
}
inline size_t index(std::string_view id,bool entity=false,bool large=false) {
    auto i=lookup(key(id,entity,large));
    return i==count?(entity?lookup("other_actor"):lookup("custom")):i;
}
inline bool animal(size_t i){return i<count && all[i].group>=Friendly && !village::villager(all[i].id) && !village::zombie(all[i].id) &&
    (!village::canConvert(all[i].id) || all[i].id=="hoglin");}
inline constexpr auto spawnSetting=lookup("mob_spawn");
inline const auto initialDisabled=[](){std::bitset<count> mask;mask.set(spawnSetting);return mask;}();
inline constexpr size_t buttonIndex=lookup("button"),plateIndex=lookup("pressure_plate");
inline constexpr bool family(size_t i){return i==buttonIndex || i==plateIndex;}
struct Filter {
    bool operator==(Filter const&)const=default;
    std::bitset<count> disabled=initialDisabled;
    std::bitset<controls::count> materialOff{};
    static constexpr size_t parent(size_t v){return v<controls::plates?buttonIndex:plateIndex;}
    bool materialEnabled(size_t v)const{return !disabled[parent(v)] && !materialOff[v];}
    void setGroup(size_t i,bool off){
        disabled.set(i,off);
        if(family(i))for(size_t v=0;v<controls::count;++v)if(parent(v)==i)materialOff.reset(v);
    }
    // A fully disabled family uses the old single key. Enabling one material
    // expands that key into per-material exclusions for the other members.
    void setMaterial(size_t v,bool off){
        auto i=parent(v);
        if(disabled[i]){
            if(off)return;
            disabled.reset(i);
            for(size_t n=0;n<controls::count;++n)if(parent(n)==i)materialOff.set(n);
        }
        materialOff.set(v,off);
        if(!off)return;
        for(size_t n=0;n<controls::count;++n)if(parent(n)==i && !materialOff[n])return;
        setGroup(i,true);
    }
    // The opt-in tips are not a reason to inspect every crosshair target.
    bool needsTargetCheck()const{return materialOff.any() || (disabled.any() && disabled!=initialDisabled);}
    bool allows(std::string_view id,bool entity=false,bool large=false)const{
        if(!entity && materialOff.any()){
            auto v=controls::find(id);
            if(v<controls::count)return materialEnabled(v);
        }
        return disabled.none() || !disabled[index(id,entity,large)];
    }
};
}
}
