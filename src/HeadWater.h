#pragma once
#include <cmath>
#include <string_view>

namespace peek::village {
// Sample only the eye voxel. Water on the floor or above a dry ceiling
// cannot establish a soak. Older client SDKs provide the head attachment.
inline auto eyePoint(auto const& mob){
    if constexpr(requires{mob.getEyePos();})return mob.getEyePos();
    else return mob.getHeadPos();
}
inline bool wetHead(auto const& mob,auto& region){
    auto eye=eyePoint(mob);
    if(!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z) ||
       std::abs(eye.x)>30000000 || std::abs(eye.z)>30000000 ||
       eye.y<region.getMinHeight() || eye.y>=region.getMaxHeight())return false;
    BlockPos pos{int(std::floor(eye.x)),int(std::floor(eye.y)),int(std::floor(eye.z))};
    if(!region.getChunkAt(pos))return false;
    auto waterAtEye=[&](auto const& fluid){
        auto id=types::base(fluid.getTypeName());
        if(id=="bubble_column")return true;
        if(id!="water" && id!="flowing_water")return false;
        // Only rule out eyes clearly above a shallow flow. Source and
        // falling water, as well as packs without depth data, still rely
        // on the game's immersion/timer state. Never read the tile above.
        auto states=blockStates(fluid);
        int depth=states?tagNumber(*states,"liquid_depth",-1):-1;
        return depth<1 || depth>7 || (eye.y-pos.y)*8.f<8-depth;
    };
    auto const& block=region.getBlock(pos);
    auto id=types::base(block.getTypeName());
    if(id=="water" || id=="flowing_water" || id=="bubble_column")return waterAtEye(block);
    // Bedrock stores a waterlogged block's actual fluid in a separate layer.
    if(!waterAtEye(region.getLiquidBlock(pos)))return false;
    if(id.starts_with("double_stone_block_slab") || id.ends_with("_double_slab") ||
       id=="double_wooden_slab" || id=="double_slab" || id.ends_with("_slab_double"))return false;
    if(id.ends_with("_slab") || id=="stone_block_slab" || id.starts_with("stone_block_slab")){
        if(auto states=blockStates(block)){
            auto half=tagText(*states,"minecraft:vertical_half",12);
            if(half.empty())half=tagText(*states,"vertical_half",12);
            int top=half=="top"?1:half=="bottom"?0:tagNumber(*states,"top_slot_bit",-1);
            if(top==0 || top==1)return (eye.y-pos.y<.5f)==(top==1);
        }
        return false; // With no half-state the eye may be inside the slab.
    }
    return true;
}
} // namespace peek::village
