#pragma once
#include "VillageStroke.h"
#include "OverlaySight.h"
#include "VillageBatch.h"

namespace peek::camera {
// Filled HUD geometry is drawn after the depth pass. No world shader, depth
// clear or separate entity-effects callback is needed to see the links.
struct VillageCanvas {
    MinecraftUIRenderContext& ui;
    Vec3 eye;
    VillageStroke mesh;
    float w,h,focal,pixel,alpha;
    unsigned marks=0;
    bool lightFrames=false;
    bool batched=false;
    bool solidBatch=false;
    static constexpr unsigned residentMark=1u,siteMark=2u;
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
    VillageBatch* batch=nullptr;
#endif

    static VillageCanvas create(MinecraftUIRenderContext& ui,Sight const& sight,
                                float w,float h,float pixel,Rendered const& shot){
        // First frame on a new target: the actual hit ray is already known
        // even when no projection was captured during the previous frame.
        auto eye=vector3(sight.eye),forward=vector3(sight.direction);
        float len=std::hypot(forward.x,forward.z);
        Vec3 right=len>1.e-6f?Vec3{-forward.z/len,0,forward.x/len}:Vec3{1,0,0};
        Vec3 up{-right.z*forward.y,right.z*forward.x-right.x*forward.z,right.x*forward.y};
        float zoom=1.428148f,alpha=1.f; // 70 degrees until the camera is sampled.
        if(shot.owner==&ui.mClient && Clock::now()-shot.when<std::chrono::milliseconds(200)
           && distance(shot.eye,sight.eye)<12. && std::abs(length(shot.forward)-1)<.001
           && std::abs(length(shot.right)-1)<.02 && std::abs(length(shot.up)-1)<.02){
            eye=vector3(shot.eye);
            forward=vector3(shot.forward);
            right=vector3(shot.right);
            up=vector3(shot.up);
            if(shot.zoom>.1f && shot.zoom<20.f)zoom=shot.zoom;
            if(std::isfinite(shot.alpha))alpha=std::clamp(shot.alpha,0.f,1.f);
        }
        if(!(pixel>.01f && pixel<=1.f))pixel=1.f;
        float focal=.5f*h*zoom;
        return {ui,eye,{right,up,forward,pixel/focal},w,h,focal,pixel,alpha};
    }
    // A horizontal or vertical edge takes one fill. For sloped edges, clip
    // to the viewport first, then rasterise across the shorter dimension.
    // The budget is independent of world distance and near-plane crossings.
    void quad(Vec3 const* v,unsigned tint,bool smooth,unsigned role,float coverage=1.f){
        float x[4],y[4];
        for(int i=0;i<4;++i){
            float z=mesh.dot(v[i],mesh.forward);
            if(!(z>.001f))return;
            float proj=focal/z;
            x[i]=w*.5f+mesh.dot(v[i],mesh.right)*proj;
            y[i]=h*.5f-mesh.dot(v[i],mesh.up)*proj;
            if(!std::isfinite(x[i]) || !std::isfinite(y[i]))return;
        }
        float x0=(x[0]+x[1])*.5f,y0=(y[0]+y[1])*.5f;
        float dx=(x[2]+x[3])*.5f-x0,dy=(y[2]+y[3])*.5f-y0;
        float begin=0,end=1;
        auto clip=[&](float p,float d,float limit){
            float pad=10.f*pixel;
            if(std::abs(d)<1.e-5f)return p>=-pad && p<=limit+pad;
            float a=(-pad-p)/d,b=(limit+pad-p)/d;
            begin=std::max(begin,std::min(a,b));end=std::min(end,std::max(a,b));
            return begin<end;
        };
        if(!clip(x0,dx,w) || !clip(y0,dy,h))return;
        auto outside=[](float const* a,float limit){
            auto limits=std::minmax_element(a,a+4);
            return *limits.second<=0 || *limits.first>=limit;
        };
        if(outside(x,w) || outside(y,h))return;
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
        if(batch){
            batch->ribbon(x,y,begin,end,tint,pixel,smooth,coverage);
            marks|=role;
            return;
        }
#endif
        float span=std::min(std::abs(dx),std::abs(dy))*(end-begin);
        // A rotated ribbon projects to less than its nominal width. Group
        // by the actual stroke width instead so a 45° line doesn't cost
        // 40% more calls than a shallow one. Keep tapering tips precise.
        bool flat=std::abs(dx)>=std::abs(dy);
        float ex=std::min(std::abs(x[1]-x[0]),std::abs(x[2]-x[3]));
        float ey=std::min(std::abs(y[1]-y[0]),std::abs(y[2]-y[3]));
        float thickness=std::sqrt(ex*ex+ey*ey);
        float stride=std::clamp(thickness*.94f,pixel,3.f*pixel);
        int steps=int(std::clamp(std::ceil(span/stride-.01f),1.f,128.f));
        // Avoid inflating a batched strip while retaining a continuous
        // opaque core. Apply the trim along the minor axis only.
        float trim=.5f*std::min(.65f*(flat?ey:ex),std::max(0.f,std::min(span/steps,stride)-pixel));
        float tx=flat?0.f:trim,ty=flat?trim:0.f;
        auto edge=[](float const* v,float t){
            auto a=v[0]+(v[3]-v[0])*t,b=v[1]+(v[2]-v[1])*t;
            return std::pair{std::min(a,b),std::max(a,b)};
        };
        auto l=edge(x,begin),u=edge(y,begin);
        mce::Color color(tint);
        // Split a diagonal into a solid centre and a partial-coverage edge.
        // Inset along the normal, never past the centreline. Exact horizontal
        // and vertical edges retain their single crisp fill and pixel width.
        float fx=0,fy=0;
        if(smooth && span>.5f*pixel){
            float feather=.5f*pixel/std::sqrt(dx*dx+dy*dy);
            float inset=thickness<1.54f*pixel?.25f:.49f;
            fx=std::min(feather*std::abs(dy),inset*(ex-2.f*tx));
            fy=std::min(feather*std::abs(dx),inset*(ey-2.f*ty));
        }
        auto fill=[&](float left,float right,float top,float bottom,float opacity){
            left=std::max(0.f,left);right=std::min(w,right);
            top=std::max(0.f,top);bottom=std::min(h,bottom);
            if(right<=left || bottom<=top)return;
            ui.fillRectangle(RectangleArea{left,right,top,bottom},color,opacity*coverage);
            marks|=role;
        };
        for(int j=1;j<=steps;++j){
            float t=begin+(end-begin)*j/steps;
            auto r=edge(x,t),d=edge(y,t);
            float left=std::min(l.first,r.first)+tx,right=std::max(l.second,r.second)-tx;
            float top=std::min(u.first,d.first)+ty,bottom=std::max(u.second,d.second)-ty;
            if(fx+fy>0.f)fill(left-fx,right+fx,top-fy,bottom+fy,.36f);
            fill(left+fx,right-fx,top+fy,bottom-fy,1.f);
            l=r;u=d;
        }
    }
    // Use the actual number of visible box vertices after near-plane clipping.
    // A link and its arrow always retain antialiasing, including on slow frames.
    void submit(unsigned tint,unsigned boxVertices=0,unsigned role=siteMark){
        auto frameOpacity=OverlaySight::opacity(false),lineOpacity=OverlaySight::opacity(true);
        for(unsigned i=0;i+3<mesh.count;i+=4)
            quad(mesh.vertices.data()+i,tint,!lightFrames || i>=boxVertices,role,i<boxVertices?frameOpacity:lineOpacity);
        mesh.count=0;
    }
    // A screen-facing crown sits above the resolved pillow, independent of its
    // orientation and outline thickness. It never changes the bed hit geometry.
    static constexpr unsigned crownInk=0x40260e,crownGold=0xffd64b,crownLight=0xfff2a2;
    void crown(Vec3 lo,Vec3 hi){
        if(!VillageStroke::finite(lo) || !VillageStroke::finite(hi) ||
           lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z)return;
        Vec3 mid{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f};
        float depth=mesh.dot(mid,mesh.forward);
        if(!(depth>.055f))return;
        float x=w*.5f+mesh.dot(mid,mesh.right)*(focal/depth);
        float top=h;
        for(int i=0;i<8;++i){
            Vec3 p{(i&1)?hi.x:lo.x,(i&2)?hi.y:lo.y,(i&4)?hi.z:lo.z};
            float z=mesh.dot(p,mesh.forward);
            if(!(z>.055f))return;
            top=std::min(top,h*.5f-mesh.dot(p,mesh.up)*(focal/z));
        }
        float unit=pixel*std::clamp(std::round(h/(440.f*pixel)),1.f,4.f);
        float left=pixel*std::round((x-6.5f*unit)/pixel);
        float y=pixel*std::floor((top-11.f*unit-2.f*pixel)/pixel);
        if(!(top<h && left>=0 && left+13*unit<=w && y>=0 && y+9*unit<=h))return;
        auto patch=[&](int a,int b,int width,int height,unsigned tint){
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
            if(batch){
                batch->rectangle(left+a*unit,left+(a+width)*unit,y+b*unit,y+(b+height)*unit,tint,OverlaySight::opacity(false));
                return;
            }
#endif
            ui.fillRectangle(RectangleArea{left+a*unit,left+(a+width)*unit,y+b*unit,y+(b+height)*unit},
                             mce::Color(tint),OverlaySight::opacity(false));
        };
        patch(5,0,3,5,crownInk);
        patch(4,2,5,3,crownInk);
        patch(0,1,3,4,crownInk);patch(10,1,3,4,crownInk);
        patch(1,3,11,6,crownInk);
        patch(1,2,1,2,crownGold);patch(11,2,1,2,crownGold);
        patch(6,1,1,2,crownLight);patch(5,3,3,2,crownGold);
        patch(2,4,2,1,crownGold);patch(9,4,2,1,crownGold);
        patch(2,5,9,1,crownGold);patch(2,7,9,1,crownLight);
        marks|=siteMark;
    }
    void flush(){
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
        if(batch){
            auto* draw=batch;
            batch=nullptr;
            draw->flush();
            batched=draw->count>0;
            solidBatch=batched && draw->solid.has_value();
            return;
        }
#endif
        if(marks)ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
    }
};
} // namespace peek::camera
