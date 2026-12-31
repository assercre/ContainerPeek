#pragma once
#include "ExtraData.h"
#include "Preferences.h"
#include "HarvestOverlay.h"
#ifndef PEEK_SIGNALS_TEST
#include "CameraGuide.h"
#endif

namespace peek::camera {
// The chief's own pillow has priority over every village-centre box,
// even if the calculated centre is on a different block. Text is separate.
inline uint64_t villageRouteMask(uint64_t mask,bool chiefBedDrawn){
    return chiefBedDrawn ? mask & ~extra::bit(22) : mask;
}
inline uint64_t visibleRouteMask(uint64_t mask,bool holdForDetails,bool expanded){
    // Route tracing is an explicit toggle. Releasing Inspect hides transient
    // details but must not cancel the route just enabled with that key.
    return holdForDetails && !expanded?mask&extra::bit(19):mask;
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
using CropFrameMap=std::array<uint8_t,32>;
inline void paintRoute(VillageCanvas& canvas,ExtraData const& data,uint64_t mask,int width,Preferences const* prefs=nullptr,bool backup=false,CropFrameMap const* crops=nullptr){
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
    HarvestOverlay harvest(canvas);
    auto const& marks=data.marks;
    size_t n=std::min<size_t>(marks.size(),32);
    for(size_t i=0;i<n;++i){
        auto const& m=marks[i];
        if(m.id==18 || !extra::enabled(mask,m.id))continue; // ignore legacy rail marks too
        Vec3 p=point(m);
        if(m.id==22){
            // A village centre is a landmark, not a claim by the current villager.
            if(OverlaySight::point(OverlayKind::Centre,eye,p,true))box(p,.52f,.52f,weight.frame,prefs && m.rgb==0xffad45?prefs->heartColor:m.rgb);
            continue;
        }
        if(m.id==35){
            int frame=Preferences::RipeFrame;
            if(crops && (*crops)[i]>=Preferences::WheatFrame && (*crops)[i]<Preferences::ReceiverFrame)frame=(*crops)[i];
            harvest.plant(p,prefs?prefs->frameColor(frame,m.rgb):m.rgb);
            continue;
        }
        if(m.id==11){
            p.y-=.42f;
            if(OverlaySight::point(OverlayKind::Dust,eye,p,true,true))
                box(p,.46f,.065f,weight.frame,prefs?prefs->frameColor(Preferences::DustFrame,m.rgb):m.rgb);
            continue;
        }
        if(m.id!=19)continue;
        unsigned ink=m.rgb;
        // State is defined by the original mark, never by a user's chosen RGB.
        if(prefs){
            if(m.rgb==0xff5147)ink=prefs->frameColor(Preferences::BlockedFrame);
            else if(m.rgb==0xff903b)ink=prefs->frameColor(Preferences::PoweredFrame);
            else if(m.rgb==0x7fff86)ink=prefs->frameColor(Preferences::ReceiverFrame);
            else if(m.rgb==0x59e4fc)ink=prefs->frameColor(backup?Preferences::BackupFlow:Preferences::PrimaryFlow);
        }
        bool first=i==0 || !consecutive(marks[i-1],m);
        bool last=i+1==n || !consecutive(m,marks[i+1]);
        if(!first && OverlaySight::link(OverlayKind::Flow,eye,point(marks[i-1]),p,true)){
            mesh.segment(point(marks[i-1]),p,weight.line,true);
            canvas.submit(ink);
        }
        // Mark endpoints in 3D. Between them use just a screen-facing
        // square for the intermediate hoppers.
        if(!OverlaySight::point(OverlayKind::Hopper,eye,p,true,true))continue;
        if(first || last || m.rgb==0xff5147 || m.rgb==0xff903b){
            if(!backup || i!=0)box(p,.495f,.495f,weight.frame,ink);
        }else{
            float z=mesh.dot(p,mesh.forward);
            if(!(z>.055f))continue;
            float r=mesh.unit*z*3.5f;
            Vec3 a{p.x-r*mesh.right.x,p.y-r*mesh.right.y,p.z-r*mesh.right.z};
            Vec3 b{p.x+r*mesh.right.x,p.y+r*mesh.right.y,p.z+r*mesh.right.z};
            mesh.segment(a,b,7.f);
            canvas.submit(ink,mesh.count);
        }
    }
    harvest.draw();
    canvas.flush();
}
#if !defined(PEEK_SIGNALS_TEST) || defined(PEEK_VILLAGE_BATCH_TEST)
// The legacy wire mark only includes a position. Resolve its crop locally
// when an override is in use, without issuing a new query on each frame.
inline CropFrameMap const& cropFramesFor(ExtraData const& data,Target target,BlockSource& region){
    struct Cache {
        BlockSource* source{};
        Target origin{};
        std::chrono::steady_clock::time_point until{};
        std::vector<ExtraMark> marks;
        CropFrameMap frames{};
    };
    static thread_local Cache cache;
    auto now=std::chrono::steady_clock::now();
    if(cache.source==&region && cache.origin==target && now<cache.until && cache.marks==data.marks)return cache.frames;
    cache.source=&region;cache.origin=target;cache.marks=data.marks;
    cache.until=now+std::chrono::milliseconds(250);
    cache.frames.fill(0);
    for(size_t i=0;i<std::min(cache.frames.size(),data.marks.size());++i){
        auto const& m=data.marks[i];
        if(m.id!=35 || std::abs(int64_t(m.x)-target.x)>4 || std::abs(int64_t(m.z)-target.z)>4 ||
           std::abs(int64_t(m.y)-target.y)>1)continue;
        BlockPos p{m.x,m.y,m.z};
        if(region.getChunkAt(p))cache.frames[i]=uint8_t(Preferences::cropFrame(region.getBlock(p).getTypeName()));
    }
    return cache.frames;
}
inline void routeMarks(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,
                       Preview const& preview,uint64_t mask,Layout const& style,BlockSource& region,
                       std::optional<Target> drawnBed,bool reduced){
    if(preview.extra.marks.empty() || preview.target.dim!=sight.dim || !(w>0 && h>0))return;
    if(std::none_of(preview.extra.marks.begin(),preview.extra.marks.end(),
                    [&](auto const& m){return (m.id==19 || m.id==22 || m.id==35 || m.id==11) && extra::enabled(mask,m.id);}))return;
    Rendered shot;
    {std::lock_guard guard(frameMutex);shot=frame;}
    auto canvas=VillageCanvas::create(ui,sight,w,h,pixel,shot);
    // Keep the secondary pillow and ordinary route in the same pass. A
    // mark takes at most 12 edges and three arrow strips, each with two
    // antialias strips. The optional pillow is resolved before paintRoute.
    auto n=static_cast<unsigned>(std::min<size_t>(32,preview.extra.marks.size()));
    VillageBatch batch(ui,144u+180u*n);
    if(batch.usable())canvas.batch=&batch;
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
    auto paint=[&](ExtraData const& data){
        auto crops=extra::enabled(mask,35) && style.customCrops() &&
            std::any_of(data.marks.begin(),data.marks.end(),[](auto const& m){return m.id==35;})
            ?&cropFramesFor(data,preview.target,region):nullptr;
        paintRoute(canvas,data,mask,style.villageWidth,&style,false,crops);
    };
    if(style.tools.farmRange && extra::enabled(mask,35) && !preview.resident){
        auto visible=preview.extra;
        std::erase_if(visible.marks,[&](ExtraMark const& m){
            return m.id==35 && (std::abs(int64_t(m.x)-preview.target.x)>2 || std::abs(int64_t(m.z)-preview.target.z)>2);
        });
        paint(visible);
    }else paint(preview.extra);
}
#endif
} // namespace peek::camera
