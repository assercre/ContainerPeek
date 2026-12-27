#pragma once
#include <mc/client/gui/screens/ScreenContext.h>
#include <mc/client/renderer/RenderMaterialGroup.h>
#include <mc/client/renderer/Tessellator.h>
#include <mc/common/client/renderer/helpers/MeshHelpers.h>
#include <mc/deps/minecraft_renderer/resources/UIActorOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIThumbnailMeshOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIMeshOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIStructureVolumeOffscreenCaptureDescription.h>
using OffscreenCaptureDescription=std::variant<std::monostate,UIActorOffscreenCaptureDescription,UIThumbnailMeshOffscreenCaptureDescription,UIMeshOffscreenCaptureDescription,UIStructureVolumeOffscreenCaptureDescription>;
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
} // namespace peek::camera
