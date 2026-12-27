#pragma once
#include "ExtraData.h"
#ifndef PEEK_SIGNALS_TEST
#include "CameraGuide.h"
#endif

namespace peek::camera {
// The chief's own pillow has priority over every village-centre box,
// even if the calculated centre is on a different block. Text is separate.
inline uint64_t villageRouteMask(uint64_t mask,bool chiefBedDrawn){
    return chiefBedDrawn ? mask & ~extra::bit(22) : mask;
}
inline bool showSecondaryPillow(bool enabled,bool resident,uint32_t rank,ExtraMark const& m){
    return enabled && resident && rank>1 && m.id==22 && m.rgb==extra::centreOnChiefBed;
}
// A mark list is a single snapshot. Only neighbouring positions of the
// same route are linked, never points from unrelated or hidden features.
inline bool consecutive(ExtraMark const& a,ExtraMark const& b){
    if(a.id!=b.id)return false;
    auto delta=[](int x,int y){return std::abs(int64_t(x)-int64_t(y));};
    auto horizontal=delta(a.x,b.x)+delta(a.z,b.z),rise=delta(a.y,b.y);
    return a.id==19 && ((horizontal==1 && rise==0) || (horizontal==0 && b.y<a.y && rise==1));
}
inline void paintRoute(VillageCanvas& canvas,ExtraData const& data,uint64_t mask,int width){
    auto weight=linkWeight(width);
    auto& mesh=canvas.mesh;
    auto eye=canvas.eye;
    auto point=[&](ExtraMark const& m){
        return Vec3{float(m.x)-eye.x+.5f,float(m.y)-eye.y+.5f,float(m.z)-eye.z+.5f};
    };
    auto box=[&](Vec3 p,float x,float y,float width,unsigned rgb){
        mesh.box({p.x-x,p.y-y,p.z-x},{p.x+x,p.y+y,p.z+x},width);
        canvas.submit(rgb,mesh.count);
    };
    auto const& marks=data.marks;
    size_t n=std::min<size_t>(marks.size(),32);
    for(size_t i=0;i<n;++i){
        auto const& m=marks[i];
        if(m.id==18 || !extra::enabled(mask,m.id))continue; // ignore legacy rail marks too
        Vec3 p=point(m);
        if(m.id==22){
            // A village centre is a landmark, not a claim by the current villager.
            box(p,.52f,.52f,weight.frame,m.rgb);
            continue;
        }
        if(m.id!=19)continue;
        bool first=i==0 || !consecutive(marks[i-1],m);
        bool last=i+1==n || !consecutive(m,marks[i+1]);
        if(!first){
            mesh.segment(point(marks[i-1]),p,weight.line,true);
            canvas.submit(m.rgb);
        }
        // Mark endpoints in 3D. Between them use just a screen-facing
        // square for the intermediate hoppers.
        if(first || last){
            box(p,.495f,.495f,weight.frame,m.rgb);
        }else{
            float z=mesh.dot(p,mesh.forward);
            if(!(z>.055f))continue;
            float r=mesh.unit*z*3.5f;
            Vec3 a{p.x-r*mesh.right.x,p.y-r*mesh.right.y,p.z-r*mesh.right.z};
            Vec3 b{p.x+r*mesh.right.x,p.y+r*mesh.right.y,p.z+r*mesh.right.z};
            mesh.segment(a,b,7.f);
            canvas.submit(m.rgb);
        }
    }
    canvas.flush();
}
#ifndef PEEK_SIGNALS_TEST
inline void routeMarks(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
                       Preview const& preview,uint64_t mask,Layout const& style,BlockSource& region,
                       std::optional<Target> drawnBed,bool reduced){
    if(preview.extra.marks.empty() || preview.target.dim!=sight.dim || !(w>0 && h>0))return;
    if(std::none_of(preview.extra.marks.begin(),preview.extra.marks.end(),
                    [&](auto const& m){return (m.id==19 || m.id==22) && extra::enabled(mask,m.id);}))return;
    Rendered shot;
    {std::lock_guard guard(frameMutex);shot=frame;}
    auto canvas=VillageCanvas::create(ui,sight,w,h,pixel,shot);
    canvas.lightFrames=reduced && preview.resident.has_value();
    if(preview.resident && extra::enabled(mask,22)){
        auto const& r=*preview.resident;
        bool enabled=style.tools.showChiefBed && style.villageLine && style.filters.allows("bed");
        for(auto const& mark:preview.extra.marks)
            if(showSecondaryPillow(enabled,r.state==village::State::Resident,r.rank,mark)){
                centrePillow(canvas,mark,sight.dim,region,drawnBed,style);
                break;
            }
        // Old hosts can send an orange centre on a bed next to V1. Do not
        // turn that unrelated coordinate into a second ownership outline.
        mask&=~extra::bit(22);
    }
    paintRoute(canvas,preview.extra,mask,style.villageWidth);
}
#endif
} // namespace peek::camera
