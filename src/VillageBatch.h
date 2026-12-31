#pragma once
#include <array>
#if defined(LL_PLAT_C)
#include "WhiteOutline.h"
#include <mc/deps/core/renderer/RenderMaterialInfo.h>
#endif
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)

namespace peek::camera {
// Transient UI meshes for this selection only. They share neither the
// game's active tessellator nor any graphics resources across HUD frames.
struct VillageBatch {
    ScreenContext& screen;
    mce::MaterialPtr material;
    std::optional<Tessellator> vertices;
    unsigned count=0;
    struct Point2 {float x,y;};
    // A pack may lack the gradient shader. Bedrock's plain UI fill uses
    // Position alone and takes its colour from the current shader state.
    // Keep consecutive colours in paint order, including the crown. Limit
    // each group to 24 antialiased strokes even on a full harvest overlay.
    struct SolidGroup {
        mce::MaterialPtr fill{mce::RenderMaterialGroup::common(),HashedString{"ui_fill_color"}};
        struct Quad {Point2 a,b,c,d;bool fringe;};
        std::array<Quad,72> quads;
        unsigned used=0,tint=0;
        float opacity=1.f;
        SolidGroup() {}
    };
    std::optional<SolidGroup> solid;
    bool usable()const{return vertices || solid;}
    static bool ready(mce::MaterialPtr const& value){
#if defined(LL_PLAT_C)
        auto const& info=value.mRenderMaterialInfoPtr.get();
        return info && info->mPtr.get();
#else
        return value.mRenderMaterialInfoPtr;
#endif
    }
    // Two 96-vertex meshes (box and potentially clipped link runs), one
    // resident (12 edges), up to three strips per edge, and a 13-quad crown.
    static constexpr unsigned capacity=((24*2+12)*3+13)*4;
    // Bedrock 26.60 ui_fill_gradient accepts Position + Color. The
    // flushImages label is not a material name and a placeholder can
    // be non-null yet render no pixels.
    explicit VillageBatch(MinecraftUIRenderContext& ui,unsigned reserve=capacity)
        : screen(ui.mScreenContext),
          material(mce::RenderMaterialGroup::common(),HashedString{"ui_fill_gradient"}) {
#if defined(LL_PLAT_C)
        if(screen.tessellator.mBufferResourceService.expired())return;
#endif
        if(screen.camera.projectionMatrixStack->stack->empty())return;
        auto const& p=*screen.camera.projectionMatrixStack->top()._m;
        // Perspective passes are not HUD coordinates. Keep the existing
        // rectangle renderer if a pack supplies a different drawing context.
        if(!(std::abs(p[2][3])<.001f && std::abs(p[3][3]-1.f)<.001f))return;
        if(!ready(material)){
            solid.emplace();
            if(!ready(solid->fill))solid.reset();
            // submitSolid creates a tessellator only for nonempty passes.
            return;
        }
        vertices.emplace(screen.tessellator.mBufferResourceService);
        vertices->begin({},mce::PrimitiveMode::QuadList,reserve,false);
    }
    void submitSolid(){
        auto& group=*solid;
        // Side strips have mean coverage 1/2. Draw those before the solid
        // core so joined corners never dim the middle of a one-pixel line.
        for(bool fringe:{true,false}){
            bool started=false;
            for(unsigned i=0;i<group.used;++i){
                auto const& q=group.quads[i];
                if(q.fringe!=fringe)continue;
                if(!started){
                    vertices.emplace(screen.tessellator.mBufferResourceService);
                    vertices->begin({},mce::PrimitiveMode::QuadList,4*group.used,false);
                    started=true;
                }
                for(auto const& p:{q.a,q.b,q.c,q.d})vertices->vertex(p.x,p.y,0.f);
            }
            if(started){
                WhiteInk ink(screen.currentShaderColor,group.tint,group.opacity*(fringe?.5f:1.f));
                MeshHelpers::renderMeshImmediately(screen,*vertices,group.fill,OffscreenCaptureDescription{});
            }
        }
        group.used=0;
    }
    float coverage=1.f;
    void selectColor(unsigned tint,float opacity=1.f){
        coverage=opacity;
        if(!solid)return;
        if(solid->used && (solid->tint!=tint || solid->opacity!=opacity || solid->used+3>solid->quads.size()))submitSolid();
        solid->tint=tint;solid->opacity=opacity;
    }
    void quad(Point2 a,Point2 b,Point2 c,Point2 d,mce::Color const& color,float outer=1.f,float inner=1.f){
        // Keep winding consistent for both arrow wings and for UI packs
        // with backface culling. The HUD projection reverses the Y axis.
        float cross=(b.x-a.x)*(d.y-a.y)-(b.y-a.y)*(d.x-a.x);
        if(cross>0){std::swap(a,b);std::swap(c,d);std::swap(outer,inner);}
        if(solid){
            solid->quads[solid->used++]={a,b,c,d,outer!=inner};
            count+=4;
            return;
        }
        auto put=[&](Point2 point,float alpha){
            vertices->color(color.r,color.g,color.b,alpha*coverage);
            vertices->vertex(point.x,point.y,0.f);
        };
        put(a,outer);put(b,inner);put(c,inner);put(d,outer);
        count+=4;
    }
    void rectangle(float l,float r,float t,float b,unsigned tint,float opacity=1.f){
        selectColor(tint,opacity);
        quad({l,t},{l,b},{r,b},{r,t},mce::Color(tint));
    }
    // The original projected corners already encode the exact physical
    // width. Interpolate them along the clipped segment before feathering.
    // This bounds a long diagonal to 12 vertices regardless of UI scaling.
    void ribbon(float const* x,float const* y,float begin,float end,unsigned tint,float pixel,bool smooth,float opacity=1.f){
        selectColor(tint,opacity);
        auto along=[&](int a,int b,float k){
            return Point2{std::lerp(x[a],x[b],k),std::lerp(y[a],y[b],k)};
        };
        auto a=along(0,3,begin),b=along(1,2,begin),c=along(1,2,end),d=along(0,3,end);
        mce::Color color(tint);
        float dx=x[1]-x[0],dy=y[1]-y[0];
        float thickness=std::sqrt(dx*dx+dy*dy);
        if(!smooth || !(thickness>.01f*pixel)){
            quad(a,b,c,d,color);
            return;
        }
        // Leave at least half a physical pixel of opaque core on a 1px
        // segment. Linear edge coverage is centred on the nominal boundary.
        float ratio=std::min(.25f,.5f*pixel/thickness);
        auto offset=[&](Point2 p,float side){return Point2{p.x+side*dx*ratio,p.y+side*dy*ratio};};
        auto i=offset(a,1),j=offset(b,-1),k=offset(c,-1),l=offset(d,1);
        quad(i,j,k,l,color);
        quad(offset(a,-1),i,l,offset(d,-1),color,0.f,1.f);
        quad(j,offset(b,1),offset(c,1),k,color,1.f,0.f);
    }
    void flush(){
        if(!count)return;
        if(solid){submitSolid();return;}
        WhiteInk neutral(screen.currentShaderColor);
        MeshHelpers::renderMeshImmediately(screen,*vertices,material,OffscreenCaptureDescription{});
    }
};
} // namespace peek::camera
#endif
