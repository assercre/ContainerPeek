#pragma once
#include "PreviewTypes.h"
#include <array>
#include <string_view>

namespace peek::livestock {
// Bedrock 26.60.5. Representative vanilla locations or acquisition methods.
// These are reference hints, not a live spawn check or a claim of origin.
namespace spawn_detail {
struct Rule { std::string_view id,hint; };
inline constexpr Rule rules[]={
    {"villager_v2","村庄里或由僵尸村民净化而来"},
    {"zombie_villager_v2","暗处生成或由村民感染而来"},
    {"cow","草方块上 · 亮度 7–15"},
    {"sheep","草方块上 · 亮度 7–15"},
    {"pig","草方块上 · 亮度 7–15"},
    {"chicken","草方块上 · 亮度 7–15"},
    {"mooshroom","蘑菇岛 · 亮度 9–15"},
    {"horse","平原、热带草原的草方块上"},
    {"donkey","平原、草甸或热带草原的草地"},
    {"mule","让马和驴繁殖"},
    {"llama","热带草原或风袭丘陵的草地"},
    {"goat","积雪山坡、尖峭或冰封山峰"},
    {"rabbit","沙漠、针叶林或繁花森林"},
    {"camel","沙漠的沙地或砂岩上"},
    {"wolf","针叶林等地 · 亮度 7–15"},
    {"cat","村庄里或沼泽小屋旁"},
    {"ocelot","丛林草地 · 亮度 7–15"},
    {"parrot","丛林草地 · 亮度 7–15"},
    {"fox","针叶林或雪林 · 亮度 7–15"},
    {"bee","平原、繁花森林等地的蜂巢"},
    {"panda","丛林草地，竹林更常见"},
    {"polar_bear","积雪平原或冻洋的冰面"},
    {"armadillo","热带草原或恶地 · 亮度 7–15"},
    {"sniffer","在暖水海洋废墟刷出蛋再孵化"},
    {"turtle","温暖海滩的沙地 · Y 60–67"},
    {"axolotl","繁茂洞穴的黏土上方水中"},
    {"dolphin","除冷水海洋、冻洋外的海域"},
    {"strider","下界的熔岩面上"},
    {"hoglin","下界的绯红森林"},
    {"happy_ghast","让干恶魂泡水，再养大幼体"},
    {"nautilus","海洋水中 · Y 38–58"},
    {"tadpole","由水面上的青蛙卵孵化"},
    {"frog","沼泽、红树林沼泽或蝌蚪长大"},
    {"cod","暖水海洋以外的海中 · Y 0–64"},
    {"salmon","河流或暖水海洋以外的海中"},
    {"pufferfish","暖水或温水海洋中"},
    {"tropicalfish","暖海、温海或繁茂洞穴的水中"},
    {"squid","河流或海洋中"},
    {"glow_squid","地下水中 · Y −64 至 30"},
    {"bat","主世界地下 · 亮度 0–4"},
    {"allay","掠夺者前哨站或林地府邸的牢笼"},
    {"iron_golem","村庄生成，或用铁块和雕刻南瓜搭建"},
    {"copper_golem","在铜块上放雕刻南瓜"},
    {"zombie_nautilus","海中，由持三叉戟的溺尸骑乘"},
    {"snow_golem","两个雪块叠放，顶上加雕刻南瓜"},
    {"slime","史莱姆区块 Y < 40 或夜间沼泽"},
    {"magma_cube","下界的玄武岩三角洲较常见"},
    {"creaking","主世界夜晚由树心生成"},
    {"sulfur_cube","硫黄洞穴 · 每群 2–4 只"},
    {"zombie","主世界夜间或黑暗洞穴中"},
    {"skeleton","主世界夜间或黑暗洞穴中"},
    {"creeper","主世界夜间或黑暗洞穴中"},
    {"spider","主世界夜间或黑暗洞穴中"},
    {"husk","沙漠露天的暗处"},
    {"piglin","下界荒地或绯红森林"},
    {"piglin_brute","随堡垒遗迹生成"},
    {"warden","天然幽匿尖啸体，警告达 4 级"},
    {"wandering_trader","主世界玩家附近随机出现"},
    {"blaze","下界要塞或要塞里的烈焰人刷怪笼"},
    {"bogged","沼泽或红树林沼泽的暗处"},
    {"breeze","试炼密室里的试炼刷怪笼"},
    {"cave_spider","废弃矿井刷怪笼或硫黄洞穴暗处"},
    {"drowned","暗处的河海水中，僵尸溺水也可转化"},
    {"elder_guardian","随海底神殿生成"},
    {"ender_dragon","末地中央岛，也能用末影水晶复活"},
    {"enderman","末地或下界诡异森林较常见"},
    {"endermite","投掷末影珍珠传送时偶尔出现"},
    {"evocation_illager","林地府邸或村庄袭击中"},
    {"vindicator","林地府邸或村庄袭击中"},
    {"ghast","下界荒地或灵魂沙峡谷的开阔处"},
    {"guardian","海底神殿周围的水中"},
    {"ravager","村庄袭击中随队出现"},
    {"trader_llama","随流浪商人一起出现"},
    {"phantom","连续三天没睡后，夜间露天处"},
    {"pillager","掠夺者前哨站、巡逻队或袭击中"},
    {"shulker","末地城或末地船上"},
    {"silverfish","被虫蚀的方块或要塞里的刷怪笼"},
    {"skeleton_horse","雷暴中闪电落点偶尔生成陷阱马"},
    {"stray","雪地暗处或骷髅在细雪中转化"},
    {"vex","由唤魔者施法召唤"},
    {"witch","沼泽小屋、暗处或袭击中"},
    {"wither","T 形灵魂沙上放三个凋灵骷髅头"},
    {"wither_skeleton","下界要塞的暗处"},
    {"zoglin","疣猪兽离开下界后转化"},
    {"zombie_horse","平原或热带草原的暗处，带僵尸骑手"},
    {"zombie_pigman","下界荒地或猪灵离开下界后转化"},
    {"parched","沙漠地表的暗处"},
    {"camel_husk","沙漠暗处的沙地，带有骑手"},
};
// Use the existing preview type index. No entity-side memory, file reads,
// allocations, or spawn table scans are needed during play.
inline constexpr auto hints=[]{
    std::array<std::string_view,types::count> result{};
    for(auto const& rule:rules){
        auto i=types::lookup(rule.id);
        if(i<result.size())result[i]=rule.hint;
    }
    return result;
}();
static_assert([]{
    size_t named=0;
    for(auto text:hints)if(!text.empty())++named;
    return named==std::size(rules);
}(),"Missing or duplicate spawn hint ID");
}
inline std::string_view spawnHint(std::string_view id){
    auto i=types::lookup(types::key(id,true));
    return i<types::count?spawn_detail::hints[i]:std::string_view{};
}
} // namespace peek::livestock
