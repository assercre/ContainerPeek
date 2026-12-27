#pragma once
#include "PreviewTypes.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace peek {
inline unsigned mix(unsigned a,unsigned b,unsigned pct) {
    auto channel=[&](int shift) {return ((((a>>shift)&255)*(100-pct)+((b>>shift)&255)*pct+50)/100)<<shift;};
    return channel(16)|channel(8)|channel(0);
}
inline unsigned shulkerColor(std::string_view id,int aux=-1) {
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(!id.ends_with("shulker_box"))return 0;
    constexpr std::string_view dye[]={"white","orange","magenta","light_blue","yellow","lime","pink","gray",
        "light_gray","cyan","purple","blue","brown","green","red","black"};
    constexpr unsigned rgb[]={0xe9eef0,0xeb7824,0xba4fc2,0x49addd,0xf5c636,0x88bf27,0xe886aa,0x495055,
        0x9b9d97,0x239599,0x843bbe,0x414eac,0x855635,0x63852c,0xb43b36,0x26262c};
    if(id=="shulker_box")return aux>=0 && aux<16?rgb[aux]:0x956fa8;
    if(!id.ends_with("_shulker_box"))return 0;
    id.remove_suffix(12);
    if(id=="undyed")return 0x956fa8;
    if(id=="silver")return rgb[8];
    for(size_t i=0;i<16;++i)if(id==dye[i])return rgb[i];
    return 0;
}
// Keep colors keyed to preview identities, including separate single and
// large chests. A registry change must not silently recolor subsequent IDs.
struct ObjectTint { std::string_view id; unsigned rgb; };
inline constexpr ObjectTint tints[]={
    {"chest",0xe39739}, {"trapped_chest",0xce6047}, {"double_chest",0xd98731},
    {"double_trapped_chest",0xb94a37}, {"barrel",0xae753c}, {"ender_chest",0x366f72},
    {"shulker_box",0x956fa8}, {"copper_chest",0xc8784f}, {"double_copper_chest",0xb56542},
    {"decorated_pot",0xbf7255}, {"chiseled_bookshelf",0xb58b49}, {"custom",0x9aa6af},
    {"furnace",0x82868b}, {"blast_furnace",0x657481}, {"smoker",0x926b47},
    {"brewing_stand",0x9465bd}, {"hopper",0x626c77}, {"dispenser",0x7b8792},
    {"dropper",0x8b9297}, {"crafter",0xb05d40}, {"campfire",0xed8c2e},
    {"soul_campfire",0x29c6cb}, {"chemistry_table",0x649cb0}, {"frame",0xb67d49},
    {"glow_frame",0xeca94e}, {"shelf",0xb88952}, {"lectern",0xbf874f},
    {"jukebox",0x924e45}, {"flower_pot",0xc97b59}, {"suspicious_sand",0xd7bb72},
    {"suspicious_gravel",0x90887d}, {"noteblock",0xa56646}, {"beacon",0x48d7d2},
    {"composter",0x8e9f46}, {"cauldron",0x587ca0}, {"farmland",0x916638}, {"last_seen",0x8696b0}, {"bed",0xbc5d58}, {"job_site",0xbb904a},
    {"wheat",0xeac04f}, {"carrots",0xef8636}, {"potatoes",0xc79a49},
    {"beetroot",0xb64860}, {"pumpkin_stem",0xe98626}, {"melon_stem",0x84ad3c},
    {"nether_wart",0xa33046}, {"cocoa",0xa46031}, {"sweet_berry_bush",0xc54859},
    {"torchflower_crop",0xef7038}, {"pitcher_crop",0x7261bf}, {"reeds",0x95c558},
    {"bamboo",0x89ae47}, {"kelp",0x468954}, {"cactus",0x458447}, {"cave_vines",0xe79d35}, {"sapling",0x679f43},
    {"mangrove_propagule",0x8eab5b}, {"activator_rail",0xb06a5d}, {"golden_rail",0xd9aa46},
    {"redstone_wire",0xc4443e}, {"unpowered_repeater",0xc4655a},
    {"unpowered_comparator",0xb3534c}, {"bee_nest",0xe4a638}, {"piston",0xa48754}, {"sticky_piston",0x81ad54}, {"observer",0x786971}, {"detector_rail",0xc25839},
    {"beehive",0xca913f},
    {"mob_spawner",0x455f78}, {"chest_minecart",0xc28e4c}, {"hopper_minecart",0x798793},
    {"chest_boat",0xc99b59}, {"chest_raft",0xd0b44a}, {"armor_stand",0xb8945f},
    {"other_actor",0x9aa6af}, {"villager_v2",0xb78361}, {"zombie_villager_v2",0x819448},
    {"cow",0x966a51}, {"sheep",0xe9eef0},
    {"pig",0xed9ca4}, {"chicken",0xe7d6b6}, {"mooshroom",0xc5453c},
    {"horse",0x996343}, {"donkey",0x96857a}, {"mule",0x8c7358},
    {"llama",0xdabc8b}, {"goat",0xdfdbce}, {"rabbit",0xc59975},
    {"camel",0xc08d59}, {"wolf",0xa5b0bc}, {"cat",0xd99856},
    {"ocelot",0xd7ac56}, {"fox",0xe87938}, {"bee",0xeaae33},
    {"panda",0x83908d}, {"polar_bear",0xe5eff3}, {"armadillo",0xb86f51},
    {"sniffer",0x7f9a4d}, {"turtle",0x5ca765}, {"axolotl",0xf097ba},
    {"dolphin",0x749eb9}, {"strider",0xc64b49}, {"hoglin",0xb77669},
    {"happy_ghast",0xd0dce6}, {"nautilus",0xe8aa88}, {"tadpole",0x84624e},
    {"frog",0x92b445},
    {"cod",0xccb083},
    {"salmon",0xce7769},
    {"pufferfish",0xe5b747},
    {"tropicalfish",0xf28d53},
    {"squid",0x53718d},
    {"glow_squid",0x26b7b0},
    {"parrot",0xd66b55},
    {"bat",0x867266},
    {"allay",0x56d7ed},
    {"iron_golem",0xc8c5b1},
    {"copper_golem",0xbf764e},
    {"zombie_nautilus",0x62a6a3},
    {"snow_golem",0xe2ecff},
    {"slime",0x7ace5b},
    {"magma_cube",0xcb4925},
    {"creaking",0xcc8c54},
    {"sulfur_cube",0xc7dc32},
    {"mob_retention",0x96c888},
    {"mob_health",0xd95d5d}, {"zombie",0x75945e}, {"husk",0xaa925d}, {"skeleton",0xb1b7b8},
    {"piglin",0xcd9276}, {"piglin_brute",0x92604b},
    {"warden",0x257b82}, {"wandering_trader",0x4b72aa},
    {"crafting_table",0xb87f42},{"creaking_heart",0xd5904e},{"mob_spawn",0x4da97a},
    {"blaze",0xefa12d},
    {"bogged",0x647b50},
    {"breeze",0x8597c7},
    {"cave_spider",0x335c68},
    {"creeper",0x6d9f44},
    {"drowned",0x478781},
    {"elder_guardian",0x968876},
    {"ender_dragon",0x604374},
    {"enderman",0x694790},
    {"endermite",0x78528b},
    {"evocation_illager",0x818483},
    {"ghast",0xd3d3d3},
    {"guardian",0x548f8a},
    {"ravager",0x796e69},
    {"trader_llama",0xae8959},
    {"phantom",0x536ca6},
    {"pillager",0x6b6662},
    {"shulker",0x956ca0},
    {"silverfish",0x7c8186},
    {"skeleton_horse",0xc0b89f},
    {"stray",0x8095a1},
    {"spider",0x513331},
    {"vex",0x94aaca},
    {"vindicator",0x585c61},
    {"witch",0x764598},
    {"wither",0x443b46},
    {"wither_skeleton",0x464545},
    {"zoglin",0xbe827a},
    {"zombie_horse",0x81905a},
    {"zombie_pigman",0xc78078},
    {"parched",0xaf8654},
    {"camel_husk",0x977641},
    {"lever",0x996842},
    {"daylight_detector",0xceac70},
    {"redstone_torch",0xd2433e},
    {"redstone_lamp",0xca7131},
    {"redstone_block",0xbb2020},
    {"button",0x9b8764},
    {"pressure_plate",0x938976},
};
static_assert([](){
    if(std::size(tints)!=types::count)return false;
    for(size_t i=0;i<types::count;++i)
        if(tints[i].id!=types::all[i].id || !tints[i].rgb || tints[i].rgb>0xffffff)return false;
    return true;
}());
// Only these actors use the synced variant to choose their outer coat.
// Keep unknown variants on the species palette (including add-on variants).
struct Coat {
    std::string_view key;
    unsigned colors[11];
};
inline constexpr Coat coats[]={
    {"cat",{0xf8f4ee,0x46434a,0xee8b32,0xbba38a,0x929ba6,0xe6b387,0xe6d5b3,0xb6a38f,0x9b7e65,0x383442,0xa9a5a3}},
    {"horse",{0xf2ede3,0xd6b984,0xb8653d,0x945933,0x38353b,0x96989c,0x593f35}},
    {"llama",{0xe4c896,0xf2f1e9,0x946035,0x878286}},
    {"rabbit",{0xa48062,0xf9f7f0,0x403945,0xc7b7ab,0xe8c988,0x97928f}},
    {"fox",{0xe87938,0xf4f7ff}},
    {"axolotl",{0xf097ba,0x99dce5,0xf1bd49,0x92654c,0x8191d9}},
    {"mooshroom",{0xc5453c,0x946048}},
    {"frog",{0xd88d59,0x86ac4e,0xe4d9c8}},
    {"parrot",{0xe05041,0x5084ce,0x89be43,0x50b4be,0x989ba3}},
};
inline constexpr Coat const* coat(std::string_view key){
    if(key=="trader_llama")key="llama";
    for(auto const& entry:coats)if(entry.key==key)return &entry;
    return nullptr;
}
inline unsigned indexedTint(std::string_view id,size_t index,int variant=-1){
    if(index>=types::count)return 0x9aa6af;
    auto name=types::base(id);
    auto key=tints[index].id;
    if(key=="shulker_box"){
        if(auto dye=shulkerColor(id,variant))return dye;
    }
    // The game's PaletteColor indices match the sixteen item dyes.
    if(key=="sheep" && variant>=0 && variant<16)return shulkerColor("shulker_box",variant);
    if(variant>=0 && variant<11)if(auto palette=coat(key);palette && palette->colors[variant])
        return palette->colors[variant];
    if(key=="copper_chest" || key=="double_copper_chest"){
        if(name.find("oxidized_")!=name.npos)return 0x479887;
        if(name.find("weathered_")!=name.npos)return 0x76a488;
        if(name.find("exposed_")!=name.npos)return 0xaf876d;
    }
    if(name=="lava_cauldron")return 0xee8536;
    if(name=="powder_snow_cauldron")return 0xc7e5f6;
    return tints[index].rgb;
}
inline unsigned autoTint(std::string_view id,bool actor=false,int variant=-1){
    // The settings palette passes registry names even without a live block.
    bool large=!actor && types::base(id).starts_with("double_");
    return indexedTint(id,types::index(id,actor,large),variant);
}
struct Style {
    std::string panel,cell;
    unsigned title=0x3f3f3f;
};
inline bool chestStyle(std::string_view id) {
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    return id=="chest" || id.ends_with("_chest") || id=="barrel" || id.ends_with("shulker_box")
        || id=="chest_minecart" || id.ends_with("chest_boat") || id.ends_with("chest_raft");
}
}
