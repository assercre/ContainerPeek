#include "../src/EquipmentLabels.h"
#include <iostream>
#include <cassert>
int main(int argc,char** argv){
    using namespace peek;
    assert(argc==2);
    extra::gear::load(std::filesystem::path(argv[1])/"data"/"resource_packs"/"vanilla"/"texts");
    int checked=0;
    for(int i=0;i<5;++i){
        auto lang=loc::Lang(i);
        auto const& map=extra::gear::names[i];
        if(i!=4)assert(map.size()>500 && map.contains("golden_sword"));
        std::cout<<loc::codes[i]<<" ("<<map.size()<<") ";
        for(auto key:{"golden_sword","iron_axe","wheat_seeds","pumpkin_seeds","melon_seeds","beetroot_seeds","golden_carrot","golden_apple","enchanted_golden_apple"}){
            auto s=extra::gear::item(key,lang);
            assert(!s.empty() && s.find('_')==s.npos);
            std::cout<<s<<" · ";
        }
        std::cout<<"\n";
        auto checkFood=[&](std::string_view id){
            auto name=extra::gear::item(id,lang);
            auto raw=std::string(id);std::replace(raw.begin(),raw.end(),'_',' ');
            if(name.empty() || name.find('_')!=name.npos || name==raw || name.find('.')!=name.npos){
                std::cerr<<"Untranslated: "<<loc::codes[i]<<" "<<id<<" -> "<<name<<"\n";std::exit(3);
            }
            ++checked;
        };
        for(auto const& d:extra::breeding::diets)for(auto ids=d.foods;!ids.empty();){
            auto end=ids.find(' ');checkFood(ids.substr(0,end));
            if(end==ids.npos)break;
            ids.remove_prefix(end+1);
        }
        for(auto id:{"rabbit","cooked_rabbit","rotten_flesh","cooked_fish","cooked_salmon",
            "oxeye_daisy","cornflower","lily_of_the_valley","dandelion","wither_rose","sunflower",
            "lilac","rose_bush","peony","flowering_azalea","azalea_leaves_flowered","mangrove_propagule",
            "pitcher_plant","torchflower","cherry_leaves","pink_petals","wildflowers","cactus_flower",
            "chorus_flower","spore_blossom","tropical_fish","mutton","cooked_mutton","cod"})checkFood(id);
        auto fish=extra::gear::item("minecraft:tropical_fish_bucket",lang);
        std::cout<<loc::codes[i]<<" "<<fish<<"\n";
        if(!i)assert(fish=="热带鱼桶");
    }
    std::cout<<"PASS: "<<checked<<" food labels checked, including buckets, meat and flowers\n";
}
