#pragma once
#include "HeartBond.h"
#include "ExtraData.h"
#include "Breeding.h"
#include "MobFacts.h"
#include "MobDetails.h"
#include <algorithm>
#include "NatureLabels.h"
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <optional>

namespace peek::extra::gear {
using Names=std::unordered_map<std::string,std::string>;
inline std::array<Names,5> names;
// Load names from the running instance once, outside the drawing path. Do
// not change the game language, or use an item ID to construct a file path.
inline void load(std::filesystem::path const& texts){
    for(size_t i=0;i<names.size();++i){
        auto& map=names[i];
        if(!map.empty())continue;
        std::ifstream in(texts/(std::string(loc::codes[i])+".lang"),std::ios::binary);
        if(!in)continue;
        std::string s;
        while(std::getline(in,s)){
            std::string_view v=s;
            if(!v.starts_with("item.") && !v.starts_with("tile."))continue;
            v.remove_prefix(5);
            auto pos=v.find(".name=");
            bool bundle=pos==v.npos && (v.starts_with("bundle=") || v.find("_bundle=")!=v.npos);
            if(bundle)pos=v.find('=');
            if(pos==v.npos || pos==0 || pos>70)continue;
            auto id=v.substr(0,pos);
            v.remove_prefix(pos+(bundle?1:6));
            v=v.substr(0,v.find_first_of("\t\r#"));
            while(!v.empty() && v.back()==' ')v.remove_suffix(1);
            if(v.empty() || v.size()>135 || v.find('%')!=v.npos)continue;
            map.try_emplace(std::string(id),v);
            if(id.starts_with("spawn_egg.entity."))map.try_emplace(std::string(id.substr(17))+"_spawn_egg",v);
            else if(id.starts_with("chest_boat.") || id.starts_with("boat.")){
                auto wood=id.substr(id.find('.')+1);
                bool storage=id.starts_with("chest_boat.");
                std::string key(wood=="big_oak"?"dark_oak":wood);
                if(storage)key+="_chest";
                map.try_emplace(key+(wood=="bamboo"?"_raft":"_boat"),v);
            }else if(id.starts_with("dye.") || id.starts_with("cushion.")){
                auto color=id.substr(id.find('.')+1);
                if(id.starts_with("dye.") && (color=="white" || color=="black" || color=="blue" || color=="brown"))continue;
                if(color.ends_with("_new"))color.remove_suffix(4);
                if(color=="lightBlue")color="light_blue";
                if(color=="silver")color="light_gray";
                map.try_emplace(std::string(color)+(id.starts_with("dye.")?"_dye":"_cushion"),v);
            }
        }
        static constexpr std::pair<char const*,char const*> blocks[]={
#include "BlockAliases.inc"
        };
        for(auto [id,key]:blocks)if(auto it=map.find(key);it!=map.end())map.try_emplace(id,it->second);
        if(i==size_t(loc::Lang::Chinese)){
            static constexpr std::pair<char const*,char const*> older[]={
                {"concrete","混凝土"},
                {"concretePowder","混凝土粉末"},
                {"coral","珊瑚"},
                {"coral_block","珊瑚块"},
                {"coral_fan","珊瑚扇"},
                {"coral_fan_dead","失活的珊瑚扇"},
                {"coral_fan_hang","墙上的珊瑚扇"},
                {"coral_fan_hang2","墙上的珊瑚扇"},
                {"coral_fan_hang3","墙上的珊瑚扇"},
                {"deprecated_purpur_block_1","旧版紫珀块"},
                {"deprecated_purpur_block_2","旧版紫珀块"},
                {"double_stone_slab2","双层石台阶"},
                {"double_stone_slab3","双层石台阶"},
                {"double_stone_slab4","双层石台阶"},
                {"info_update","方块更新提示"},
                {"info_update2","方块更新提示"},
                {"lava_cauldron","熔岩炼药锅"},
                {"leaves2","树叶"},
                {"log2","原木"},
                {"movingBlock","移动中的方块"},
                {"reserved6","保留方块"},
                {"sapling","树苗"},
                {"stained_glass","染色玻璃"},
                {"stained_glass_pane","染色玻璃板"},
                {"stone_slab2","石台阶"},
                {"stone_slab3","石台阶"},
                {"stone_slab4","石台阶"},
                {"tnt","TNT 炸药"},
                {"wood","木头"},
                {"balloon","气球"},{"banner","旗帜"},{"bleach","漂白剂"},{"compound","化合物"},
                {"glow_stick","荧光棒"},{"ice_bomb","冰弹"},{"medicine","药品"},{"rapid_fertilizer","快速肥料"},
                {"potion","药水"},{"lingering_potion","滞留药水"},{"splash_potion","喷溅药水"},{"sparkler","仙女棒"},
            };
            for(auto [id,zh]:older)map.insert_or_assign(id,zh);
            for(int light=0;light<=15;++light)map["light_block_"+std::to_string(light)]="光源方块 "+std::to_string(light);
        }
    }
}
inline std::string vietnamese(std::string_view id){
    using Pair=std::pair<std::string_view,std::string_view>;
    static constexpr Pair words[]={
        {"cod_bucket","Xô cá tuyết"},{"salmon_bucket","Xô cá hồi"},{"pufferfish_bucket","Xô cá nóc"},
        {"pufferfish","Cá nóc"},{"cooked_cod","Cá tuyết chín"},{"cooked_salmon","Cá hồi chín"},
        {"poppy","Hoa anh túc"},{"blue_orchid","Hoa lan xanh"},{"allium","Hoa hành tím"},
        {"azure_bluet","Hoa thiên thảo"},{"red_tulip","Tulip đỏ"},{"orange_tulip","Tulip cam"},
        {"white_tulip","Tulip trắng"},{"pink_tulip","Tulip hồng"},{"oxeye_daisy","Cúc trắng"},
        {"cornflower","Hoa thanh cúc"},{"lily_of_the_valley","Hoa linh lan"},{"wither_rose","Hoa hồng Wither"},
        {"sunflower","Hoa hướng dương"},{"lilac","Hoa tử đinh hương"},{"rose_bush","Bụi hoa hồng"},
        {"peony","Hoa mẫu đơn"},{"flowering_azalea","Đỗ quyên có hoa"},{"azalea_leaves_flowered","Lá đỗ quyên có hoa"},
        {"mangrove_propagule","Mầm cây đước"},{"pitcher_plant","Cây nắp ấm"},{"torchflower","Hoa đuốc"},
        {"cherry_leaves","Lá anh đào"},{"pink_petals","Cánh hoa hồng"},{"wildflowers","Hoa dại"},
        {"cactus_flower","Hoa xương rồng"},{"chorus_flower","Hoa chorus"},{"spore_blossom","Hoa bào tử"},
        {"bow","Cung"},{"crossbow","Nỏ"},{"trident","Đinh ba"},{"mace","Chùy"},{"shield","Khiên"},
        {"golden_apple","Táo vàng"},{"appleEnchanted","Táo vàng phù phép"},{"golden_carrot","Cà rốt vàng"},
        {"wheat_seeds","Hạt lúa mì"},{"pumpkin_seeds","Hạt bí ngô"},{"melon_seeds","Hạt dưa hấu"},
        {"beetroot_seeds","Hạt củ dền"},{"torchflower_seeds","Hạt hoa đuốc"},{"pitcher_pod","Hạt cây nắp ấm"},
        {"wheat","Lúa mì"},{"carrot","Cà rốt"},{"potato","Khoai tây"},{"beetroot","Củ dền"},{"hay_block","Kiện rơm"},
        {"salmon","Cá hồi"},{"cod","Cá tuyết"},{"tropical_fish","Cá nhiệt đới"},{"tropical_fish_bucket","Xô cá nhiệt đới"},
        {"bamboo","Tre"},{"cactus","Xương rồng"},{"seagrass","Cỏ biển"},{"dandelion","Bồ công anh"},
        {"sweet_berries","Quả mọng ngọt"},{"glow_berries","Quả mọng phát sáng"},{"warped_fungus","Nấm kỳ dị"},
        {"crimson_fungus","Nấm đỏ thẫm"},{"spider_eye","Mắt nhện"},{"slime_ball","Bóng chất nhờn"},
        {"rotten_flesh","Thịt thối"},{"bone","Xương"},{"arrow","Mũi tên"},{"coal","Than"},
        {"copper_ingot","Phôi đồng"},{"redstone","Đá đỏ"},{"glowstone_dust","Bột đá phát sáng"},
        {"totem_of_undying","Vật tổ bất tử"},{"fishing_rod","Cần câu"},{"nautilus_shell","Vỏ ốc anh vũ"},
        {"iron_ingot","Phôi sắt"},{"gold_ingot","Phôi vàng"},{"potion","Thuốc"},{"air","Không khí"},
        {"beef","Thịt bò sống"},{"chicken","Thịt gà sống"},{"rabbit","Thịt thỏ sống"},
        {"mutton","Thịt cừu sống"},{"porkchop","Thịt heo sống"},{"cooked_beef","Bít tết"},
        {"cooked_chicken","Thịt gà chín"},{"cooked_porkchop","Thịt heo chín"},{"cooked_mutton","Thịt cừu chín"},
        {"cooked_rabbit","Thịt thỏ chín"},{"snowball","Bóng tuyết"},{"shears","Kéo"},{"apple","Táo"}};
    for(auto [key,word]:words)if(key==id)return std::string(word);
    static constexpr Pair materials[]={{"golden","vàng"},{"iron","sắt"},{"wooden","gỗ"},{"stone","đá"},
        {"copper","đồng"},{"leather","da"},{"diamond","kim cương"},{"netherite","Netherite"},{"chainmail","lưới"}};
    static constexpr Pair objects[]={{"sword","Kiếm"},{"axe","Rìu"},{"helmet","Mũ"},{"chestplate","Áo giáp"},
        {"leggings","Quần giáp"},{"boots","Ủng"},{"shovel","Xẻng"},{"hoe","Cuốc"},{"pickaxe","Cuốc chim"},{"spear","Giáo"}};
    auto cut=id.find('_');
    if(cut!=id.npos)for(auto [a,m]:materials)if(id.substr(0,cut)==a)
        for(auto [b,n]:objects)if(id.substr(cut+1)==b)return std::string(n)+" "+std::string(m);
    return {};
}
inline std::string item(std::string_view id,loc::Lang lang,bool keepUnknownId=false){
    auto original=id;
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(id=="enchanted_golden_apple" || id=="appleenchanted")id="appleEnchanted";
    if(id=="slime_ball")id="slimeball";
    if(id=="fish")id="cod";
    if(id=="cooked_fish")id="cooked_cod";
    if(id=="clownfish")id="tropical_fish";
    if(id=="muttonRaw")id="mutton";
    if(id=="muttonCooked")id="cooked_mutton";
    if(id=="seeds")id="wheat_seeds";
    std::string key(id);
    auto const& map=names[size_t(lang)];
    if(auto f=map.find(key);f!=map.end())return f->second;
    if(lang==loc::Lang::Vietnamese)if(auto s=vietnamese(id);!s.empty())return s;
    // Bedrock resource keys differ from item IDs, especially buckets,
    // old split plant variants, and raw/cooked meat. Prefer the direct key.
    static constexpr std::pair<std::string_view,std::string_view> aliases[]={
        {"bone_meal","dye.white"},{"ink_sac","dye.black"},{"cocoa_beans","dye.brown"},
        {"carrot_on_a_stick","carrotOnAStick"},{"melon_slice","melon"},{"sugar_cane","reeds"},
        {"totem_of_undying","totem"},{"glistering_melon_slice","speckled_melon"},{"turtle_scute","turtle_shell_piece"},
        {"popped_chorus_fruit","chorus_fruit_popped"},{"lodestone_compass","lodestonecompass"},
        {"item_frame","frame"},{"glow_item_frame","glow_frame"},{"empty_map","emptyMap"},{"filled_map","map"},
        {"book_and_quill","writable_book"},{"oak_door","wooden_door"},{"oak_sign","sign"},{"dark_oak_sign","darkoak_sign"},
        {"water_bucket","bucketWater"},{"lava_bucket","bucketLava"},{"powder_snow_bucket","bucketPowderSnow"},
        {"milk_bucket","milk"},{"sulfur_cube_bucket","bucketSulfurCube"},{"fire_charge","fireball"},
        {"firework_rocket","fireworks"},{"firework_star","fireworksCharge"},{"disc_fragment_5","disc_fragment"},
        {"leather_horse_armor","horsearmorleather"},{"iron_horse_armor","horsearmoriron"},
        {"golden_horse_armor","horsearmorgold"},{"diamond_horse_armor","horsearmordiamond"},
        {"stone","stone.stone"},{"oak_planks","planks.oak"},{"birch_planks","planks.birch"},
        {"spruce_planks","planks.spruce"},{"jungle_planks","planks.jungle"},
        {"dark_oak_planks","planks.big_oak"},{"acacia_planks","planks.acacia"},
        {"oak_log","log.oak"},{"birch_log","log.birch"},{"spruce_log","log.spruce"},{"jungle_log","log.jungle"},
        {"dark_oak_log","log.big_oak"},{"acacia_log","log.acacia"},{"white_wool","wool.white"},
        {"tropical_fish_bucket","bucketTropical"},{"pufferfish_bucket","bucketPuffer"},
        {"salmon_bucket","bucketSalmon"},{"cod_bucket","bucketFish"},{"axolotl_bucket","bucketAxolotl"},
        {"tadpole_bucket","bucketTadpole"},{"cod","fish"},{"cooked_cod","cooked_fish"},
        {"tropical_fish","clownfish"},{"mutton","muttonRaw"},{"cooked_mutton","muttonCooked"},
        {"seagrass","seagrass.seagrass"},{"poppy","red_flower.poppy"},{"dandelion","yellow_flower.dandelion"},
        {"blue_orchid","red_flower.blueOrchid"},{"allium","red_flower.allium"},{"azure_bluet","red_flower.houstonia"},
        {"red_tulip","red_flower.tulipRed"},{"orange_tulip","red_flower.tulipOrange"},
        {"pink_tulip","red_flower.tulipPink"},{"white_tulip","red_flower.tulipWhite"},
        {"oxeye_daisy","red_flower.oxeyeDaisy"},{"cornflower","red_flower.cornflower"},
        {"lily_of_the_valley","red_flower.lilyOfTheValley"},{"peony","double_plant.paeonia"},
        {"rose_bush","double_plant.rose"},{"sunflower","double_plant.sunflower"},{"lilac","double_plant.syringa"}
    };
    for(auto [name,resource]:aliases)if(name==id){
        if(auto it=map.find(std::string(resource));it!=map.end())return it->second;
        break;
    }
    static constexpr loc::Phrase fallback[]={
        {"lapis_lazuli","青金石","Lapis Lazuli","ラピスラズリ","청금석","Ngọc lưu ly"},
        {"tropical_fish_bucket","热带鱼桶","Bucket of Tropical Fish","熱帯魚入りバケツ","열대어가 담긴 양동이","Xô cá nhiệt đới"},
        {"beetroot_seeds","甜菜种子","Beetroot Seeds","ビートルートの種","비트 씨앗","Hạt củ dền"},
        {"melon_seeds","西瓜种子","Melon Seeds","スイカの種","수박 씨앗","Hạt dưa hấu"},
        {"pumpkin_seeds","南瓜种子","Pumpkin Seeds","カボチャの種","호박 씨앗","Hạt bí ngô"},
        {"pitcher_pod","猪笼草荚果","Pitcher Pod","ウツボカズラのさや","벌레잡이풀 꼬투리","Hạt cây nắp ấm"},
        {"torchflower_seeds","火把花种子","Torchflower Seeds","トーチフラワーの種","횃불꽃 씨앗","Hạt hoa đuốc"},
        {"golden_sword","金剑","Golden Sword","金の剣","금 검","Kiếm vàng"},
        {"iron_axe","铁斧","Iron Axe","鉄の斧","철 도끼","Rìu sắt"},
        {"slimeball","黏液球","Slimeball","スライムボール","슬라임볼","Bóng chất nhờn"},
        {"seagrass","海草","Seagrass","海草","해초","Cỏ biển"},
        {"cod","生鳕鱼","Raw Cod","生鱈","생대구","Cá tuyết sống"},
        {"salmon","生鲑鱼","Raw Salmon","生鮭","생연어","Cá hồi sống"},
        {"hay_block","干草块","Hay Bale","干草の俵","건초 더미","Kiện rơm"},
        {"golden_carrot","金胡萝卜","Golden Carrot","金のニンジン","황금 당근","Cà rốt vàng"},
        {"golden_apple","金苹果","Golden Apple","金のリンゴ","황금 사과","Táo vàng"},
        {"appleEnchanted","附魔金苹果","Enchanted Golden Apple","エンチャントされた金のリンゴ","마법이 부여된 황금 사과","Táo vàng phù phép"},
        {"wheat_seeds","小麦种子","Wheat Seeds","小麦の種","밀 씨앗","Hạt lúa mì"}};
    for(auto const& term:fallback)if(term.key==id)return std::string(term.get(lang));
    if(id.starts_with("music_disc_"))if(auto it=map.find("record");it!=map.end())
        return it->second+" · "+std::string(id.substr(11));
    if(keepUnknownId)return std::string(original);
    auto const& english=names[size_t(loc::Lang::English)];
    if(auto f=english.find(key);f!=english.end())return f->second;
    for(char& c:key)if(c=='_')c=' ';
    return key;
}
struct State {
    bool hands,tame,full;
    breeding::Diet const* diet=nullptr;
    livestock::Facts facts{};
    heart::State source=heart::State::None;
    std::array<int,3> position{};
    livestock::Details details{};
    bool operator==(State const&)const=default;
};
// Older peers send a single slash-separated row. Split at item boundaries,
// keep stack counts and translate the actual ID independently of the label.
inline void append(std::vector<std::string>& lines,ExtraLine const& line,loc::Lang lang,std::optional<State> const& actor){
    auto text=std::string_view(line.text);
    if(line.id==20){
        // Older servers appended an unavailable daily quota to a valid state.
        if(text=="今日剩余补货未知")return;
        if(text=="已补货 · 今日剩余未知")text="已补货";
        if(text=="已补货 · 今日剩余未知 · 局部")text="已补货 · 局部";
    }
    if(actor && !actor->hands && (line.id==28 || line.id==29))return;
    if(line.id==26){
        if(text=="需驯服" || text=="已驯服"){
            if(actor)text=actor->tame?"已驯服":"需驯服";
        }else if(text=="需满血" && actor && actor->full)return;
    }
    if(line.id==21 && text.find(" → ")!=text.npos){
        std::string trade;
        while(!text.empty()){
            auto sep=std::min({text.find(" + "),text.find(" → "),text.find(" · ")});
            auto value=text.substr(0,sep);
            auto count=value.find(" ×");
            trade+=item(value.substr(0,count),lang);
            if(count!=value.npos)trade+=value.substr(count);
            if(sep==text.npos)break;
            text.remove_prefix(sep);
            if(text.starts_with(" · ")){trade+=text;break;}
            auto op=text.substr(0,text.find(' ',1)+1);
            trade+=op;text.remove_prefix(op.size());
        }
        lines.push_back(std::move(trade));
        return;
    }
    if(line.id==28 || line.id==29 || (line.id==26 && text.starts_with("繁殖食物 "))){
        auto pos=text.find(' ');
        if(pos!=text.npos){
            auto label=translateNature(text.substr(0,pos),lang);
            text.remove_prefix(pos+1);
            while(!text.empty()){
                auto end=text.find(" / ");
                auto value=text.substr(0,end);
                auto count=value.find(" ×");
                if(!value.empty() && value!="…"){
                    auto name=item(value.substr(0,count),lang);
                    if(count!=value.npos)name+=value.substr(count);
                    lines.push_back(label+"  "+name);
                }
                if(end==text.npos)break;
                text.remove_prefix(end+3);
            }
            return;
        }
    }
    lines.push_back(translateNature(text,lang));
}
// Called only when the snapshot, actor state or language changes. Merge both
// old slash lists and current ID rows before measuring the very first card.
inline void foodRows(std::vector<std::string>& out,ExtraData const& data,loc::Lang lang,std::optional<State> const& actor,bool listAll=false){
    ExtraData subset;
    for(auto const& line:data.lines)if(line.id==26 && !line.text.starts_with(heart::prefix) && !line.text.starts_with("复制冷却 ") &&
            line.text!="已涂蜡" && line.text!="未涂蜡" && !livestock::statusOnly(line.text))subset.lines.push_back(line);
    if(actor)breeding::hints(subset,actor->diet,actor->tame,actor->full);
    if(subset.lines.empty())return;
    auto title=translateNature("繁殖食物",lang);
    auto prefix=title+"  ";
    // Long, equivalent choices share one stable row, including a legacy
    // slash list. Taming and full-health requirements remain separate.
    static constexpr loc::Phrase groups[]={
        {"bee","花","Flowers","花","꽃","Hoa"},
        {"wolf","肉类","Meat","肉類","고기","Thịt"},
        {"nautilus","鱼或鱼桶","Fish or fish buckets","魚・魚入りバケツ","물고기 또는 물고기 양동이","Cá hoặc xô cá"},
        {"chicken","种子","Seeds","種","씨앗","Hạt giống"}
    };
    std::string_view group;
    if(!listAll && actor && actor->diet)for(auto const& g:groups)if(g.key==actor->diet->id){group=g.get(lang);break;}
    std::vector<std::string> foods;
    for(auto const& r:subset.lines){
        if(!r.text.starts_with("繁殖食物 ")){
            if(r.text=="需驯服" || r.text=="已驯服"){
                if(actor && actor->tame && !actor->details.taming.empty())continue;
                bool tamed=actor?actor->tame:r.text=="已驯服";
                out.push_back(translateNature(tamed?"已驯服":"驯服后才能繁殖",lang));
            }else{
                append(out,r,lang,actor);
            }
            continue;
        }
        if(!group.empty())continue;
        auto start=foods.size();
        append(foods,r,lang,actor);
        for(size_t i=start;i<foods.size();++i)if(foods[i].starts_with(prefix))foods[i].erase(0,prefix.size());
    }
    if(!group.empty()){out.push_back(prefix+std::string(group));return;}
    if(foods.empty())return;
    auto width=[](std::string_view s){
        int w=0;
        for(unsigned char c:s)if((c&192)!=128)w+=c<128?(c==' '?4:7):10;
        return w;
    };
    if(foods.size()==1 && width(prefix)+width(foods.front())<=159){out.push_back(prefix+foods.front());return;}
    out.push_back(title);
    std::string sep=lang==loc::Lang::Chinese || lang==loc::Lang::Japanese?"、":", ";
    for(size_t i=0;i<foods.size();++i){
        auto row=std::move(foods[i]);
        if(i+1<foods.size() && width(row)+width(sep)+width(foods[i+1])<=159){
            row+=sep;row+=foods[++i];
        }
        out.push_back(std::move(row));
    }
}
}
