#pragma once
#include "VillagePins.h"
#include "VillageWatch.h"
#include "CameraGuide.h"

namespace peek::camera {
// Draw a given village once even when several pinned villagers share it.
struct VillageFrames {
    std::array<village::Area,6> drawn{};
    std::array<uint64_t,5> tracked{};
    int count=0,n=0;
    bool managed(uint64_t id)const{
        return id && std::find(tracked.begin(),tracked.begin()+n,id)!=tracked.begin()+n;
    }
    void draw(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
              village::Area const& area,Layout const& style){
        if(!(style.village.bounds || style.village.iron) || !area.valid() ||
           !(w>0 && h>0) || count>=int(drawn.size()))return;
        for(int i=0;i<count;++i)if(drawn[i].same(area))return;
        drawn[count++]=area;
        Rendered shot;
        {std::lock_guard lock(frameMutex);shot=frame;}
        auto canvas=VillageCanvas::create(ui,sight,w,h,pixel,shot);
        auto rel=[&](ExtraMark const& m){return Vec3{m.x-canvas.eye.x,m.y-canvas.eye.y,m.z-canvas.eye.z};};
        VillageBatch batch(ui);
        if(batch.usable())canvas.batch=&batch;
        auto box=[&](village::Area const& zone,unsigned color,OverlayKind kind){
            if(!zone.valid())return;
            OverlaySight::bounds(kind,canvas.mesh,canvas.eye,rel(zone.lo),rel(zone.hi),linkWeight(style.villageWidth).frame,1024.f);
            canvas.submit(color,canvas.mesh.count);
        };
        if(style.village.bounds)box(area,style.frameColor(Preferences::TownFrame),OverlayKind::Village);
        if(style.village.iron)box(area.iron(),style.frameColor(Preferences::IronFrame),OverlayKind::Iron);
        canvas.flush();
    }
    void pins(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
              Level& level,Layout const& style){
        struct Marker {village::ResidentKey key;village::Area area;bool box,chief;};
        std::array<Marker,5> copy{};
        size_t total=0;
        {
            auto& list=village::pinned;
            std::lock_guard guard(list.mutex);
            if(list.dim!=sight.dim || !list.count)return;
            for(size_t i=0;i<list.count;++i){
                auto& p=list.rows[i];
                if(p.loaded)copy[total++]={p.key,p.area,p.box,p.rank==1};
            }
        }
        for(size_t i=0;i<total;++i){
            auto& m=copy[i];
            auto* a=level.getRuntimeEntity(ActorRuntimeID{m.key.runtime},false);
            if(!a || village::Watch::identity(a,sight.dim)!=m.key || a->isInvisible())continue;
            tracked[n++]=m.key.runtime;
            draw(ui,sight,w,h,pixel,m.area,style);
            if(!m.box || !style.village.residentBox)continue;
            Rendered shot;
            {std::lock_guard lock(frameMutex);shot=frame;}
            auto canvas=VillageCanvas::create(ui,sight,w,h,pixel,shot);
            SiteSelection marker{};
            marker.block=forEntity(sight.dim,m.key.runtime);marker.runtime=m.key.runtime;
            marker.width=storedLinkWidth(style.villageWidth);
            marker.person=m.chief?style.chiefColor:style.residentColor;
            paintLinks(canvas,marker,a,nullptr,{},{});
        }
    }
};
}
