#pragma once
#include "Preview.h"

namespace peek {
template<class Value>
inline std::optional<BlockInfo> plantStatus(std::string_view id,Value&& read) {
    using enum PlantStage;
    id=types::base(id);
    auto stage=[](int now,int maximum,PlantStage kind=Crop)->std::optional<BlockInfo>{
        if(now<0 || now>maximum)return {};
        return BlockInfo{InfoKind::Plant,uint8_t(now),uint8_t(maximum),uint8_t(kind)};
    };
    if(id=="wheat" || id=="carrots" || id=="potatoes" || id=="beetroot" || id=="beetroots" ||
       id=="torchflower_crop")return stage(read("growth"),7);
    if(id=="torchflower")return stage(7,7);
    if(id=="pitcher_crop")return stage(read("growth"),4);
    if(id=="pitcher_plant")return stage(4,4);
    if(id=="pumpkin_stem" || id=="melon_stem")return stage(read("growth"),7,Stem);
    if(id=="cocoa")return stage(read("age"),2);
    if(id=="nether_wart")return stage(read("age"),3);
    if(id=="sweet_berry_bush")return stage(read("growth"),3,Berries);
    if(id=="cave_vines" || id=="cave_vines_body" || id=="cave_vines_head" ||
       id=="cave_vines_body_with_berries" || id=="cave_vines_head_with_berries")
        return stage(id.ends_with("_with_berries"),1,Vine);
    if(id=="reeds" || id=="sugar_cane" || id=="cactus")return stage(read("age"),15,Segment);
    if(id=="sapling" || id.ends_with("_sapling"))return stage(read("age_bit"),1,Tree);
    if(id=="mangrove_propagule" && read("hanging")==1)return stage(read("propagule_stage"),4,Propagule);
    return {};
}
// Offsets here always refer to the selected column. The live adapter limits
// reads to the existing chunk and dimension. Skip intermediate block NBT.
template<class Name,class State,class IsTerminal>
inline std::optional<BlockInfo> columnStatus(std::string_view id,Name name,State state,IsTerminal terminal){
    using enum PlantStage;
    auto key=types::key(id);
    bool cane=key=="reeds",bamboo=key=="bamboo",kelp=key=="kelp";
    if(!cane && !bamboo && !kelp)return {};
    // Count the whole contiguous column, including manually stacked segments
    // above a natural cap. Only the tip supplies the next growth stage.
    auto same=[&](std::string_view part){
        part=types::base(part);
        return part==key || (cane && part=="sugar_cane") ||
               (bamboo && part=="bamboo_sapling") || (kelp && part=="kelp_plant");
    };
    constexpr int maxColumn=512;
    int top=0,height=1;
    auto above=types::base(name(1));
    while(same(above)){
        if(height==maxColumn)return {};
        ++top;++height;
        above=types::base(name(top+1));
    }
    for(int dy=-1;same(name(dy));--dy){
        if(height==maxColumn)return {};
        ++height;
    }
    auto card=[height](int level,int maximum,PlantStage kind){
        return BlockInfo{InfoKind::Plant,uint8_t(level),uint8_t(maximum),uint8_t(kind),0,uint16_t(height)};
    };
    if(kelp){
        // Reaching the water surface completes the visible column even if the top just reset its age.
        if(above=="air" || above=="cave_air")return card(25,25,KelpSurface);
        int age=state(top,"kelp_age");
        if(age<0)age=state(top,"age");
        if(age==25)return card(25,25,Limit);
        auto kind=(above=="water" || above=="flowing_water")?Kelp:KelpBlocked;
        if(age<0 || age>25)return card(0,0,kind);
        return card(age,25,kind);
    }
    int cap=cane?3:16;
    if(height>=cap)return card(cap,cap,Limit);
    if(bamboo){
        // On short mature stalks consult the native growth check only with
        // clear air above. A temporary ceiling alone is not a height limit.
        if(height>=12 && above=="air" && terminal(top))
            return card(height,height,Limit);
        return card(height,cap,Height);
    }
    int age=state(top,"age");
    if(age<0 || age>15)return card(0,0,Height);
    return card(age,15,Segment);
}
// Bedrock random updates are stochastic. Estimate the mean remaining time
// from current conditions, never subtract wall time from a guessed deadline.
struct PumpkinPatch {
    int fertility=4; // quarter units, starting at 1
    int choices=0;
    bool fruit=false,diagonal=false,xStem=false,zStem=false,complete=true;
    void visit(int x,int z,std::string_view id,std::string_view soil,bool wet){
        id=types::base(id);soil=types::base(soil);
        if(soil=="farmland")fertility+=(wet?3:1)*((x||z)?1:4);
        if(!x && !z)return;
        if(id=="pumpkin_stem"){
            if(x && z)diagonal=true;
            else if(x)xStem=true;
            else zStem=true;
        }
        if(x && z)return;
        if(id=="pumpkin"){fruit=true;return;}
        if(id!="air" && id!="cave_air")return;
        for(auto ground:{"farmland","dirt","coarse_dirt","dirt_with_roots","rooted_dirt",
                         "grass","grass_block","grass_path","dirt_path","podzol","mycelium",
                         "moss_block","pale_moss_block","mud","muddy_mangrove_roots"}){
            if(soil==ground){++choices;break;}
        }
    }
    BlockInfo status(int stage,int light,int rate)const{
        using enum PlantStage;
        auto card=[&](PlantStage kind,uint32_t seconds=0){
            return BlockInfo{InfoKind::Plant,uint8_t(stage),7,uint8_t(kind),seconds};
        };
        if(fruit && stage==7)return card(PumpkinFruit);
        if(!complete)return card(PumpkinMissing);
        if(!choices || fruit)return card(PumpkinSpace);
        if(!rate)return card(PumpkinPaused);
        if(light<9)return card(PumpkinDark);
        int tries=1+((diagonal || (xStem && zStem))?200:100)/fertility;
        double seconds=204.8*tries*(7-stage+4./choices)/std::max(1,rate);
        return card(Pumpkin,std::max(1,int(std::round(seconds))));
    }
};
inline std::string_view plantItem(std::string_view id){
    auto item=types::base(id);
    if(item=="carrots")return "carrot";
    if(item=="potatoes")return "potato";
    if(item=="beetroots")return "beetroot";
    if(item=="melon_stem")return "melon_seeds";
    if(item=="pumpkin_stem")return "pumpkin_seeds";
    if(item=="sweet_berry_bush")return "sweet_berries";
    if(item.starts_with("cave_vines"))return "glow_berries";
    if(item=="torchflower_crop")return "torchflower_seeds";
    if(item=="pitcher_crop")return "pitcher_pod";
    if(item=="cocoa")return "cocoa_beans";
    if(item=="sugar_cane")return "reeds";
    if(item=="bamboo_sapling")return "bamboo";
    if(item=="kelp_plant")return "kelp";
    return item;
}
inline std::string_view speciesName(std::string_view id) {
    auto i=types::lookup(types::key(id,true));
    return types::animal(i)?types::all[i].label:std::string_view{};
}
inline bool visibleStatus(Preview const& v,Layout const& l) {
    if(v.resident && v.resident->transforming())return l.showProgress;
    return !v.info || v.info->beacon() || v.info->note() || l.showProgress;
}
}
