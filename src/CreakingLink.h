#pragma once
#include "HeartBond.h"
#include "VillageCanvas.h"

namespace peek::camera {
inline void stopHeartTracking(){
    if(heartTracking.load(std::memory_order_relaxed))heartTracking.store(false,std::memory_order_relaxed);
}

// Pin the pair of world objects, never the ray or the observer's position.
// In particular a Creaking must request projection data independently of POIs.
struct CreakingFrame {
    bool requested=false;
    ~CreakingFrame(){if(!requested)stopHeartTracking();}
    void draw(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
              BlockSource& region,Target target,Actor const& actor,ExtraData const& data,Preferences const& style){
        bool reverse=!entityTarget(target);
        auto runtime=reverse?heart::read(data).runtime:runtimeId(target);
        if(sight.dim!=target.dim || !(w>0 && h>0) || !heart::matches(&actor,target.dim,runtime))return;
        BlockPos at{target.x,target.y,target.z};
        bool linked=reverse;
        if(!reverse){
            auto it=std::find_if(data.marks.begin(),data.marks.end(),[](auto const& m){return m.id==22;});
            if(it!=data.marks.end()){
                at=BlockPos{it->x,it->y,it->z};linked=true;
            }
        }
        if(linked && (!region.getChunkAt(at) || types::base(region.getBlock(at).getTypeName())!="creaking_heart")){
            if(reverse)return;
            linked=false;
        }
        requested=true;
        if(!heartTracking.load(std::memory_order_relaxed)){
            heartTracking.store(true,std::memory_order_relaxed);
            return; // Wait one world pass. Never substitute the default FOV.
        }
        Rendered shot;
        {std::lock_guard guard(frameMutex);shot=frame;}
        auto age=Clock::now()-shot.when;
        if(shot.owner!=&ui.mClient || (shot.internal && shot.dimension!=target.dim) ||
           age<Clock::duration::zero() || age>=std::chrono::milliseconds(200) ||
           !(shot.zoom>.1f && shot.zoom<20.f) || !(distance(shot.eye,sight.eye)<12.) ||
           !(std::abs(length(shot.forward)-1.)<.001 && std::abs(length(shot.right)-1.)<.02 &&
             std::abs(length(shot.up)-1.)<.02))return;
        if(!(pixel>.01f && pixel<=1.f))pixel=1.f;
        auto eye=vector3(shot.eye);
        float focal=.5f*h*shot.zoom;
        float alpha=std::isfinite(shot.alpha)?std::clamp(shot.alpha,0.f,1.f):1.f;
        VillageCanvas canvas{ui,eye,{vector3(shot.right),vector3(shot.up),vector3(shot.forward),pixel/focal},
                             w,h,focal,pixel,alpha};
        auto const& bounds=actor.getAABB();
        auto current=actor.getPosition(),smooth=actor.getInterpolatedPosition(alpha);
        Vec3 shift{smooth.x-current.x,smooth.y-current.y,smooth.z-current.z};
        if(!VillageStroke::finite(shift) || VillageStroke::dot(shift,shift)>4.f)shift=Vec3{0,0,0};
        // The same interpolated bounds drive the body and both line directions.
        auto moving=[&](Vec3 const& p,float gap){
            return Vec3{p.x-eye.x+shift.x+gap,p.y-eye.y+shift.y+gap,p.z-eye.z+shift.z+gap};
        };
        Vec3 lo=moving(bounds.min,-.06f),hi=moving(bounds.max,.06f);
        // Both directions use the local palette, even for a server-supplied mark.
        auto heartColor=style.heartColor;
        auto weight=linkWeight(style.villageWidth);
        canvas.mesh.box(lo,hi,weight.person);
        canvas.submit(style.creakingColor);
        if(linked){
            Vec3 trunk{(lo.x+hi.x)*.5f,lo.y+.06f+(hi.y-lo.y-.12f)*.65f,(lo.z+hi.z)*.5f};
            Vec3 low{float(at.x)-eye.x,float(at.y)-eye.y,float(at.z)-eye.z};
            Vec3 center{low.x+.5f,low.y+.5f,low.z+.5f};
            canvas.mesh.box(low,{low.x+1.f,low.y+1.f,low.z+1.f},weight.frame);
            canvas.submit(heartColor);
            // A box and an arrow each get a fresh bounded vertex buffer.
            canvas.mesh.segment(reverse?center:trunk,reverse?trunk:center,weight.line,true);
            canvas.submit(heartColor);
        }
        canvas.flush();
    }
};
} // namespace peek::camera
