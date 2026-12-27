#pragma once
#include "ExtraData.h"
#include <string_view>

namespace peek::extra::breeding {
// Some entity events (young, not yet tamed) remove the breedable component
// entirely. These are vanilla 26.60 hints, never evidence of a running timer.
// Actual definition items always win. Long lists use the same eight-item
// display budget as the owning-world reader.
struct Diet {
    std::string_view id,foods;
    bool tame=false,full=false;
};
inline constexpr Diet diets[]{
    {"cow","wheat"},{"sheep","wheat"},{"mooshroom","wheat"},{"goat","wheat"},
    {"pig","carrot beetroot potato"},
    {"chicken","wheat_seeds beetroot_seeds melon_seeds pumpkin_seeds pitcher_pod torchflower_seeds"},
    {"horse","golden_carrot golden_apple appleEnchanted",true},
    {"donkey","golden_carrot golden_apple appleEnchanted",true},
    {"frog","slime_ball"},{"llama","hay_block",true},{"rabbit","golden_carrot carrot dandelion"},
    {"camel","cactus"},{"cat","fish salmon",true,true},{"ocelot","fish salmon"},
    {"wolf","chicken cooked_chicken beef cooked_beef muttonRaw muttonCooked porkchop cooked_porkchop",true,true},
    {"fox","sweet_berries glow_berries"},
    {"bee","poppy blue_orchid allium azure_bluet red_tulip orange_tulip white_tulip pink_tulip"},
    {"panda","bamboo"},{"armadillo","spider_eye"},{"sniffer","torchflower_seeds"},
    {"turtle","seagrass"},{"axolotl","tropical_fish_bucket"},{"strider","warped_fungus"},
    {"hoglin","crimson_fungus"},
    {"nautilus","pufferfish_bucket cod_bucket salmon_bucket tropical_fish_bucket pufferfish fish salmon clownfish",true}
};
inline constexpr Diet const* lookup(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(id=="trader_llama")id="llama";
    for(auto const& d:diets)if(d.id==id)return &d;
    return nullptr;
}
inline void hints(ExtraData& out,Diet const* diet,bool tamed,bool full){
    if(!diet)return;
    bool status=false,health=false,food=false;
    for(auto const& line:out.lines)if(line.id==26){
        status|=line.text=="已驯服" || line.text=="需驯服";
        health|=line.text=="需满血";
        food|=line.text.starts_with("繁殖食物 ");
    }
    if(!status && diet->tame)out.add(26,tamed?"已驯服":"需驯服");
    if(!health && diet->full && !full)out.add(26,"需满血");
    if(food)return;
    for(auto items=diet->foods;!items.empty();){
        auto end=items.find(' ');
        out.add(26,"繁殖食物 "+std::string(items.substr(0,end)));
        if(end==items.npos)break;
        items.remove_prefix(end+1);
    }
}
}
