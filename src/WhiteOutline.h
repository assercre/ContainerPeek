#pragma once
#include <mc/client/gui/screens/ScreenContext.h>
#include <mc/client/renderer/RenderMaterialGroup.h>
#include <mc/client/renderer/Tessellator.h>
#include <mc/common/client/renderer/helpers/MeshHelpers.h>
#include <mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h>
#include <mc/deps/renderer/ShaderColor.h>
#include <mc/deps/renderer/MatrixStack.h>
#include <mc/deps/renderer/ViewportInfo.h>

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
// LineList has no portable line-width state. Place adjacent strokes of
// each edge one *screen* pixel apart. Using the two endpoints' own depths
// keeps the width stable for near and distant blocks at any field of view.
struct ScreenStroke {
    Vec3 right,up,forward;
    float unit; // World units per screen pixel at view depth = 1.
    int count;
    static float dot(Vec3 const& a,Vec3 const& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    template<class Sink>
    void emit(Vec3 lo,Vec3 hi,Sink& lines)const{
        if(count<=1 || !std::isfinite(unit) || unit<=0 || unit>.1f){edges(lo,hi,lines);return;}
        struct Corner {Vec3 pos;float x,y,z;};
        Corner corner[8];
        for(int i=0;i<8;++i){
            Vec3 p{(i&1)?hi.x:lo.x,(i&2)?hi.y:lo.y,(i&4)?hi.z:lo.z};
            corner[i]={p,dot(p,right),dot(p,up),dot(p,forward)};
        }
        for(int i=0;i<8;++i)for(int axis=1;axis<=4;axis<<=1){
            if(i&axis)continue;
            auto& a=corner[i];auto& b=corner[i|axis];
            // Cross-multiply instead of dividing by depth close to the eye.
            float x=b.x*a.z-a.x*b.z,y=b.y*a.z-a.y*b.z;
            float length2=x*x+y*y;
            if(!std::isfinite(length2) || length2<=1.e-14f){
                lines.vertex(a.pos.x,a.pos.y,a.pos.z);lines.vertex(b.pos.x,b.pos.y,b.pos.z);
                continue;
            }
            float d=unit/std::sqrt(length2);
            Vec3 dir{(x*up.x-y*right.x)*d,(x*up.y-y*right.y)*d,(x*up.z-y*right.z)*d};
            auto add=[&](Corner const& c,float displacement){
                float shift=c.z*displacement;
                lines.vertex(c.pos.x+dir.x*shift,c.pos.y+dir.y*shift,c.pos.z+dir.z*shift);
            };
            for(int j=0;j<count;++j){
                float offset=j-(count-1)*.5f;
                add(a,offset);add(b,offset);
            }
        }
    }
};
struct WhiteInk {
    ShaderColor& shader;
    mce::Color saved;
    explicit WhiteInk(ShaderColor& s,unsigned tint=0xffffff,float alpha=1.f):shader(s),saved(s.color){
        auto channel=[&](int shift){return float((tint>>shift)&255u)/255.f;};
        shader.color=mce::Color{channel(16),channel(8),channel(0),alpha};
        shader.dirty=true;
    }
    ~WhiteInk(){shader.color=saved;shader.dirty=true;}
};
inline bool whiteOutline(BaseActorRenderContext& ctx,BlockSource& region,BlockPos const& pos,
                         Block const& block,Layout const& layout){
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
    int width=std::isfinite(layout.outlineWidth)?int(std::clamp(layout.outlineWidth,1.f,4.f)+.5f):1;
    auto& camera=screen.camera;
    lines.begin({},mce::PrimitiveMode::LineList,24*width,false);
    // Keep vertex colors neutral, or shaders which multiply both tints
    // would apply the tint and the opacity twice.
    lines.color(1.f,1.f,1.f,1.f);
    if(width==1 || camera.viewMatrixStack->stack->empty() || camera.projectionMatrixStack->stack->empty())
        edges(lo,hi,lines);
    else {
        auto const& m=*camera.viewMatrixStack->top()._m;
        auto const& projection=*camera.projectionMatrixStack->top()._m;
        float height=screen.viewport.size->y;
        float scale=std::abs(projection[1][1])*height;
        ScreenStroke stroke{{m[0][0],m[1][0],m[2][0]}, {m[0][1],m[1][1],m[2][1]},
                            {-m[0][2],-m[1][2],-m[2][2]},scale>0?2.f/scale:0.f,width};
        stroke.emit(lo,hi,lines);
    }
    // selection_box uses current_color, not just the mesh vertex colors.
    // Scope both the transform and the tint to this one depth-tested draw.
    auto matrix=screen.camera.worldMatrixStack->push(false);
    float alpha=std::isfinite(layout.outlineAlpha)?std::clamp(layout.outlineAlpha,0.f,1.f):.92f;
    WhiteInk white(screen.currentShaderColor,layout.outlineColor,alpha);
    MeshHelpers::renderMeshImmediately(screen,lines,material,OffscreenCaptureDescription{});
    return true;
}
} // namespace peek::camera
