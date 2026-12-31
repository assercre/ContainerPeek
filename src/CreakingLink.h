#pragma once
#include "HeartBond.h"
#include "VillageLine.h"

namespace peek::camera {
// The world pass may replace a block hit only after the HUD has actually
// shown that heart. Never suppress a different target while a pair is pinned.
struct HeartHit {
    IClientInstance const* owner{};
    Target block{};
    Clock::time_point when{};
};
inline HeartHit heartHit; // guarded by frameMutex
inline bool markedHeart(IClientInstance const& client,BlockSource& region,BlockPos const& pos){
    if(!heartTracking.load(std::memory_order_relaxed))return false;
    HeartHit hit;
    {std::lock_guard lock(frameMutex);hit=heartHit;}
    if(hit.owner!=&client || hit.block.x!=pos.x || hit.block.y!=pos.y || hit.block.z!=pos.z)return false;
    auto age=Clock::now()-hit.when;
    return age>=Clock::duration::zero() && age<=std::chrono::milliseconds(220) &&
        hit.block.dim==int(region.getDimensionId()) && region.getChunkAt(pos) &&
        types::base(region.getBlock(pos).getTypeName())=="creaking_heart";
}
inline void stopHeartTracking(){
    if(!heartTracking.load(std::memory_order_relaxed))return;
    std::lock_guard lock(frameMutex);
    heartHit={};
    heartTracking.store(false,std::memory_order_relaxed);
}

// Use the live camera even when looking away from a pinned pair.
struct CreakingFrame {
    VillageMotion* motion=nullptr;
    bool requested=false;
    ~CreakingFrame(){
        if(!requested){
            stopHeartTracking();
            if(motion && (motion->resident.active || motion->job.active))*motion={};
        }
    }
    void draw(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
              BlockSource& region,Target target,Actor const& actor,ExtraData const& data,
              Layout const& style,bool reduced=false){
        bool reverse=!entityTarget(target);
        auto runtime=reverse?heart::read(data).runtime:runtimeId(target);
        if(!style.creakingLine || sight.dim!=target.dim || !(w>0 && h>0) ||
           !heart::matches(&actor,target.dim,runtime))return;
        BlockPos at{target.x,target.y,target.z};
        bool linked=reverse;
        if(!reverse && style.filters.allows("creaking_heart")){
            auto it=std::find_if(data.marks.begin(),data.marks.end(),[](auto const& m){return m.id==22;});
            if(it!=data.marks.end()){
                at=BlockPos{it->x,it->y,it->z};linked=true;
            }
        }
        Block const* block=linked && region.getChunkAt(at)?&region.getBlock(at):nullptr;
        if(block && types::base(block->getTypeName())!="creaking_heart")block=nullptr;
        if(!block && (reverse || !style.village.residentBox))return;

        requested=true;
        Rendered shot;
        {
            std::lock_guard guard(frameMutex);
            if(!heartTracking.load(std::memory_order_relaxed)){
                heartHit={};
                heartTracking.store(true,std::memory_order_relaxed);
                return; // Wait one world pass. Never substitute the default FOV.
            }
            shot=frame;
        }
        auto now=Clock::now();
        auto age=now-shot.when;
        if(shot.owner!=&ui.mClient || (shot.internal && shot.dimension!=target.dim) ||
           age<Clock::duration::zero() || age>=std::chrono::milliseconds(200) ||
           !(shot.zoom>.1f && shot.zoom<20.f) || !(distance(shot.eye,sight.eye)<12.) ||
           !(std::abs(length(shot.forward)-1.)<.001 && std::abs(length(shot.right)-1.)<.02 &&
             std::abs(length(shot.up)-1.)<.02)){
            std::lock_guard guard(frameMutex);heartHit={};
            return;
        }
        auto canvas=VillageCanvas::create(ui,sight,w,h,pixel,shot);
        canvas.lightFrames=reduced;
        SiteSelection sample{};
        sample.block=target;sample.runtime=runtime;sample.sampled=now;
        sample.width=storedLinkWidth(style.villageWidth);
        sample.transition=reduced?0:style.transition;
        sample.style=style.village.style;
        sample.outline=style.village.residentBox;
        sample.person=style.creakingColor;sample.station=style.heartColor;
        std::optional<LinkEnd> endpoint;
        if(block)endpoint=LinkEnd{{target.dim,at.x,at.y,at.z},siteOutline(region,at,*block,false,canvas.eye)};
        paintLinks(canvas,sample,&actor,motion,endpoint,{},true);
        HeartHit visible{};
        if(endpoint && sight.direct==endpoint->key && (canvas.marks&VillageCanvas::siteMark))
            visible={&ui.mClient,endpoint->key,now};
        std::lock_guard guard(frameMutex);
        heartHit=visible;
    }
};
} // namespace peek::camera
