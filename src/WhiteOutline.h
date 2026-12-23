#pragma once
#include <mc/client/gui/screens/ScreenContext.h>
#include <mc/client/renderer/RenderMaterialGroup.h>
#include <mc/client/renderer/Tessellator.h>
#include <mc/common/client/renderer/helpers/MeshHelpers.h>
#include <mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h>
#include <mc/deps/renderer/ShaderColor.h>
#include <mc/deps/renderer/MatrixStack.h>

namespace peek::camera {
// getOutline supplies world-space coordinates, including partial blocks.
// Subtract the actual render eye before expanding the box for depth testing.
template<class Sink>
inline void edges(Vec3 lo,Vec3 hi,Sink& lines){
    // Start each edge at the endpoint whose bit on that axis is zero.
    auto vertex=[&](int i){
        lines.vertex((i&1)?hi.x:lo.x,(i&2)?hi.y:lo.y,(i&4)?hi.z:lo.z);
    };
    for(int i=0;i<8;++i)for(int axis=1;axis<=4;axis<<=1){
        if(i&axis)continue;
        vertex(i);
        vertex(i|axis);
    }
}
struct WhiteInk {
    ShaderColor& shader;
    mce::Color saved;
    explicit WhiteInk(ShaderColor& s):shader(s),saved(s.color){
        shader.color=mce::Color{1.f,1.f,1.f,1.f};
        shader.dirty=true;
    }
    ~WhiteInk(){shader.color=saved;shader.dirty=true;}
};
inline bool whiteOutline(BaseActorRenderContext& ctx,BlockSource& region,BlockPos const& pos){
    auto const& block=region.getBlock(pos);
    AABB scratch;
    auto const& bounds=block.getBlockType().getOutline(block,region,pos,scratch);
    Vec3 const& eye=ctx.mImpl->mCameraPosition;
    constexpr float gap=.0025f;
    Vec3 lo{bounds.min.x-eye.x-gap,bounds.min.y-eye.y-gap,bounds.min.z-eye.z-gap};
    Vec3 hi{bounds.max.x-eye.x+gap,bounds.max.y-eye.y+gap,bounds.max.z-eye.z+gap};
    auto valid=[](float a,float b){
        return std::isfinite(a)&&std::isfinite(b)&&b>a&&b-a<64.f;
    };
    if(!valid(lo.x,hi.x)||!valid(lo.y,hi.y)||!valid(lo.z,hi.z))return false;
    ScreenContext& screen=ctx.mScreenContext;
    mce::MaterialPtr material(mce::RenderMaterialGroup::common(),HashedString{"selection_box"});
    if(!material.mRenderMaterialInfoPtr)return false;
    Tessellator lines(screen.tessellator.mBufferResourceService);
    lines.begin({},mce::PrimitiveMode::LineList,24,false);
    lines.color(1.f,1.f,1.f,1.f);
    edges(lo,hi,lines);
    // selection_box uses current_color, not just the mesh vertex colors.
    // Scope both the transform and the tint to this one depth-tested draw.
    auto matrix=screen.camera.worldMatrixStack->push(false);
    WhiteInk white(screen.currentShaderColor);
    MeshHelpers::renderMeshImmediately(screen,lines,material,OffscreenCaptureDescription{});
    return true;
}
} // namespace peek::camera
