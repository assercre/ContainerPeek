#pragma once
#include "Language.h"
#include <cstddef>
namespace peek::controls {
// One menu per family. Keep material aliases out of the saved top-level indexes.
struct Variant {
    std::string_view id;
    int ticks;
    loc::Phrase name;
    constexpr bool plate()const{return id.ends_with("_pressure_plate");}
    constexpr std::string_view timing()const{
        if(plate())return ticks==10?"检测周期 10 游戏刻":"检测周期 20 游戏刻";
        return ticks==20?"按下时长 20 游戏刻":"按下时长 30 游戏刻";
    }
};
inline constexpr Variant variants[]={
    {"stone_button",20,{"stone","石头","Stone","石","돌","Đá"}},
    {"polished_blackstone_button",20,{"polished_blackstone","磨制黑石","Polished blackstone","磨かれたブラックストーン","윤나는 흑암","Đá đen đánh bóng"}},
    {"wooden_button",30,{"wooden","橡木","Oak","オーク","참나무","Sồi"}},
    {"spruce_button",30,{"spruce","云杉木","Spruce","トウヒ","가문비나무","Vân sam"}},
    {"birch_button",30,{"birch","白桦木","Birch","シラカバ","자작나무","Bạch dương"}},
    {"jungle_button",30,{"jungle","丛林木","Jungle","ジャングル","정글나무","Rừng"}},
    {"acacia_button",30,{"acacia","金合欢木","Acacia","アカシア","아카시아나무","Keo"}},
    {"dark_oak_button",30,{"dark_oak","深色橡木","Dark oak","ダークオーク","짙은 참나무","Sồi sẫm"}},
    {"mangrove_button",30,{"mangrove","红树木","Mangrove","マングローブ","맹그로브나무","Đước"}},
    {"cherry_button",30,{"cherry","樱花木","Cherry","サクラ","벚나무","Anh đào"}},
    {"pale_oak_button",30,{"pale_oak","苍白橡木","Pale oak","ペールオーク","창백한 참나무","Sồi nhạt"}},
    {"poplar_button",30,{"poplar","白杨木","Poplar","ポプラ","포플러나무","Dương"}},
    {"bamboo_button",30,{"bamboo","竹制","Bamboo","竹","대나무","Tre"}},
    {"crimson_button",30,{"crimson","绯红木","Crimson","真紅","진홍빛","Đỏ thẫm"}},
    {"warped_button",30,{"warped","诡异木","Warped","歪んだ","뒤틀린","Kì dị"}},
    {"stone_pressure_plate",20,{"stone","石头","Stone","石","돌","Đá"}},
    {"polished_blackstone_pressure_plate",20,{"polished_blackstone","磨制黑石","Polished blackstone","磨かれたブラックストーン","윤나는 흑암","Đá đen đánh bóng"}},
    {"wooden_pressure_plate",20,{"wooden","橡木","Oak","オーク","참나무","Sồi"}},
    {"spruce_pressure_plate",20,{"spruce","云杉木","Spruce","トウヒ","가문비나무","Vân sam"}},
    {"birch_pressure_plate",20,{"birch","白桦木","Birch","シラカバ","자작나무","Bạch dương"}},
    {"jungle_pressure_plate",20,{"jungle","丛林木","Jungle","ジャングル","정글나무","Rừng"}},
    {"acacia_pressure_plate",20,{"acacia","金合欢木","Acacia","アカシア","아카시아나무","Keo"}},
    {"dark_oak_pressure_plate",20,{"dark_oak","深色橡木","Dark oak","ダークオーク","짙은 참나무","Sồi sẫm"}},
    {"mangrove_pressure_plate",20,{"mangrove","红树木","Mangrove","マングローブ","맹그로브나무","Đước"}},
    {"cherry_pressure_plate",20,{"cherry","樱花木","Cherry","サクラ","벚나무","Anh đào"}},
    {"pale_oak_pressure_plate",20,{"pale_oak","苍白橡木","Pale oak","ペールオーク","창백한 참나무","Sồi nhạt"}},
    {"poplar_pressure_plate",20,{"poplar","白杨木","Poplar","ポプラ","포플러나무","Dương"}},
    {"bamboo_pressure_plate",20,{"bamboo","竹制","Bamboo","竹","대나무","Tre"}},
    {"crimson_pressure_plate",20,{"crimson","绯红木","Crimson","真紅","진홍빛","Đỏ thẫm"}},
    {"warped_pressure_plate",20,{"warped","诡异木","Warped","歪んだ","뒤틀린","Kì dị"}},
    {"light_weighted_pressure_plate",10,{"light_weighted","轻质测重板（金）","Light (gold)","軽量用（金）","경형 (금)","Nhẹ (vàng)"}},
    {"heavy_weighted_pressure_plate",10,{"heavy_weighted","重质测重板（铁）","Heavy (iron)","重量用（鉄）","중형 (철)","Nặng (sắt)"}},
};
inline constexpr size_t count=std::size(variants);
inline constexpr size_t plates=[]{
    size_t i=0;
    while(i<count && !variants[i].plate())++i;
    return i;
}();
inline constexpr size_t find(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(id=="oak_button")id="wooden_button";
    if(id=="oak_pressure_plate")id="wooden_pressure_plate";
    bool plate=id.ends_with("_pressure_plate");
    if(!plate && !id.ends_with("_button"))return count;
    for(size_t i=plate?plates:0,end=plate?count:plates;i<end;++i)
        if(id==variants[i].id)return i;
    return count;
}
}
