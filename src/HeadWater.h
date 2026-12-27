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
    auto isWater=[](std::string_view id){return id=="water" || id=="flowing_water" || id=="bubble_column";};
    auto const& block=region.getBlock(pos);
    auto id=types::base(block.getTypeName());
    if(isWater(id))return true;
    // Bedrock stores a waterlogged block's actual fluid in a separate layer.
    if(!isWater(types::base(region.getLiquidBlock(pos).getTypeName())))return false;
    if(id.ends_with("_slab") || id=="stone_block_slab" || id.starts_with("stone_block_slab")){
        if(auto states=blockStates(block)){
            auto half=tagText(*states,"minecraft:vertical_half",12);
            if(half.empty())half=tagText(*states,"vertical_half",12);
            int top=half=="top"?1:half=="bottom"?0:tagNumber(*states,"top_slot_bit",-1);
            if(top==0 || top==1)return (eye.y-pos.y<.5f)==(top==1);
        }
    }
    return true;
}
} // namespace peek::village
