#pragma once
#include "VillageCanvas.h"

namespace peek::camera {
inline AABB siteOutline(BlockSource& region,BlockPos pos,Block const& block,bool bed,Vec3 eye){
    auto relative=[&](Vec3 const& p,float gap){
        return Vec3{p.x-eye.x+gap,p.y-eye.y+gap,p.z-eye.z+gap};
    };
    AABB scratch;
    auto const& box=block.getBlockType().getOutline(block,region,pos,scratch);
    Vec3 bottom=box.min,top=box.max;
    if(bed){
        // Some packs provide a combined bed outline. Mark just the pillow cell.
        bottom.x=std::max(bottom.x,float(pos.x));bottom.z=std::max(bottom.z,float(pos.z));
        top.x=std::min(top.x,float(pos.x)+1);top.z=std::min(top.z,float(pos.z)+1);
    }
    return {relative(bottom,-.034f),relative(top,.034f)};
}
// The world pass uses this snapshot only to suppress the vanilla bed outline.
// The HUD draws the marker in the same frame as its panel.
struct SiteSelection {
    IClientInstance const* owner{};
    Target block{};
    uint64_t runtime{};
    unsigned tint{};
    int width{};
    Clock::time_point sampled{};
    VillagerSites sites;
    bool chief=false;
    int transition=0;
    unsigned person=0x3897ff,station=0x3dff70,leaderBed=0xffab12;
    int style=0;
    bool outline=true;
    static constexpr unsigned green=0x3dff70,blue=0x3897ff,gold=0xffab12;
};
inline std::mutex siteMutex;
inline SiteSelection selection{};
inline std::atomic_bool tracking=false;
inline void clearSite(){
    if(!tracking.load(std::memory_order_relaxed))return;
    std::lock_guard lock(siteMutex);
    selection={};tracking=false;
}
struct SiteFrame {
    bool selected=false;
    SiteSelection current{};
    ~SiteFrame(){if(!selected)clearSite();}
    void show(IClientInstance const& client,Target target,uint64_t runtime,Layout const& style,VillagerSites sites={},bool isBed=false,uint32_t rank=0){
        if(!style.villageLine || (!runtime && entityTarget(target)))return;
        if(entityTarget(target)){
            if(runtimeId(target)!=runtime || !sites.valid(target.dim))return;
            if(!style.filters.allows("bed"))sites.bed.reset();
            if(!style.filters.allows("job_site"))sites.job.reset();
        }else if(isBed)sites.bed=target;
        else sites.job=target;
        if(!style.village.bedLink)sites.bed.reset();
        if(!style.village.jobLink)sites.job.reset();
        if(!sites.bed && !sites.job && (!style.village.residentBox || !entityTarget(target)))return;
        current={&client,target,runtime,style.villageColor,storedLinkWidth(style.villageWidth),Clock::now(),sites,rank==1 && sites.bed.has_value(),style.transition,
                 rank==1?style.chiefColor:style.residentColor,style.jobColor,style.chiefBedColor,
                 style.village.style,style.village.residentBox};
        std::lock_guard lock(siteMutex);
        selection=current;
        selected=true;tracking=true;
    }
};
// The coloured bed marker replaces the ordinary hit outline at the original
// hit block, even if the crosshair actually touched the foot of this bed.
inline bool markedBed(IClientInstance const& client,BlockPos const& hit){
    if(!tracking.load(std::memory_order_relaxed))return false;
    std::lock_guard lock(siteMutex);
    auto const& a=selection;
    return a.owner==&client && a.sites.bed && a.block==*a.sites.bed &&
        a.block.x==hit.x && a.block.y==hit.y && a.block.z==hit.z &&
        Clock::now()-a.sampled<=std::chrono::milliseconds(220);
}
// HUD-owned. Only time and logical IDs survive the frame. Never carry a
// world pointer, villager pose, colour or POI claim across a selection.
struct VillageMotion {
    struct Track {
        Target key{};
        uint64_t runtime{};
        Clock::time_point start{},seen{};
        bool active=false,reverse=false;
        int mode=0;

        float reveal(SiteSelection const& s,Target target){
            bool fromActor=entityTarget(s.block);
            auto now=s.sampled;
            if(!s.transition){active=false;return 1.f;}
            if(!active || runtime!=s.runtime || key!=target || reverse!=fromActor ||
               mode!=s.transition || now<seen ||
               now-seen>std::chrono::milliseconds(175)){
                key=target;runtime=s.runtime;reverse=fromActor;
                mode=s.transition;start=now;active=true;
            }
            seen=now;
            float t=std::chrono::duration<float>(now-start).count()/(mode==2?.295f:.165f);
            if(t>=1.f)return 1.f;
            return mode==2?t*t*(3.f-2.f*t):1.f-(1.f-t)*(1.f-t)*(1.f-t);
        }
    };
    Track resident,bed,job;
};
// Callers verify ownership and resolve each block once. The two link types
// share the same interpolated body, anchors, outline widths and draw batch.
struct LinkEnd {
    Target key;
    AABB bounds;
};
inline void paintLinks(VillageCanvas& canvas,SiteSelection const& sample,
                       Actor const* a,VillageMotion* motion,
                       std::optional<LinkEnd> const& station,std::optional<LinkEnd> const& pillow={},bool tree=false){
    auto const& t=sample.block;
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
    VillageBatch batch(canvas.ui);
    if(batch.usable())canvas.batch=&batch;
#endif
    auto& mesh=canvas.mesh;
    auto const& eye=canvas.eye;
    auto relative=[&](Vec3 const& p,float gap){
        return Vec3{p.x-eye.x+gap,p.y-eye.y+gap,p.z-eye.z+gap};
    };
    Vec3 lo{},hi{},head{};
    if(a){
        auto const& bounds=a->getAABB();
        auto current=a->getPosition();
        auto smooth=a->getInterpolatedPosition(canvas.alpha);
        Vec3 shift{smooth.x-current.x,smooth.y-current.y,smooth.z-current.z};
        if(!VillageStroke::finite(shift) || VillageStroke::dot(shift,shift)>4.f)shift=Vec3{0,0,0};
        auto moving=[&](Vec3 const& p,float gap){
            auto v=relative(p,gap);
            return Vec3{v.x+shift.x,v.y+shift.y,v.z+shift.z};
        };
        lo=moving(bounds.min,-.078f);hi=moving(bounds.max,.078f);
        head=Vec3{(lo.x+hi.x)*.5f,hi.y+.035f,(lo.z+hi.z)*.5f};
    }
    auto weight=linkWeight(sample.width);
    Vec3 crownLo{},crownHi{};
    bool drawCrown=false;
    bool reverse=entityTarget(t);
    auto connect=[&](std::optional<LinkEnd> const& endpoint,bool bed,unsigned color){
        auto* track=motion?(bed?&motion->bed:&motion->job):nullptr;
        if(!endpoint){if(track)track->active=false;return;}
        Vec3 min=endpoint->bounds.min,max=endpoint->bounds.max;
        Vec3 anchor{(min.x+max.x)*.5f,max.y+.04f,(min.z+max.z)*.5f};
        // Key the effect by the actual pillow even when aiming at the foot.
        // The box is always on the live outline. Only the stroke weight settles.
        float progress=track?track->reveal(sample,endpoint->key):1.f;
        float accent=1.f-progress;
        auto kind=tree?OverlayKind::Heart:bed?OverlayKind::Bed:OverlayKind::Job;
        auto line=tree?OverlayKind::HeartLink:bed?OverlayKind::BedLink:OverlayKind::JobLink;
        if(OverlaySight::point(kind,eye,OverlaySight::middle(min,max),true)){
            if(!OverlaySight::claimed(endpoint->key))mesh.box(min,max,weight.frame*(1.f+.18f*accent));
            if(bed && sample.chief){crownLo=min;crownHi=max;drawCrown=true;}
        }
        auto boxVertices=mesh.count;
        if(a)OverlaySight::trace(line,mesh,eye,reverse?head:anchor,reverse?anchor:head,weight.line,
                          .12f+.88f*progress,sample.style);
        canvas.submit(color,boxVertices);
    };
    connect(station,false,sample.station);
    connect(pillow,true,sample.chief?sample.leaderBed:sample.tint);
    if(a && sample.outline && !OverlaySight::claimed(forEntity(t.dim,sample.runtime)) && OverlaySight::body(tree?OverlayKind::Creaking:OverlayKind::Villager,eye,lo,hi)){
        float progress=motion?motion->resident.reveal(sample,forEntity(t.dim,sample.runtime)):1.f;
        mesh.box(lo,hi,weight.person*(1.f+.18f*(1.f-progress)));
        canvas.submit(sample.person,mesh.count,VillageCanvas::residentMark);
    }else if(motion)motion->resident.active=false;
    if(drawCrown)canvas.crown(crownLo,crownHi);
    canvas.flush();
}
inline void villageLine(VillageCanvas& canvas,SiteSelection const& sample,
                        BlockSource& region,Actor const* a,VillageMotion* motion=nullptr,std::optional<Target>* drawnBed=nullptr){
    if(drawnBed)drawnBed->reset();
    auto const& t=sample.block;
    if(a && (!a->isInWorld() || !a->isAlive() || a->getRuntimeID().rawID!=sample.runtime ||
       int(a->getDimensionId())!=t.dim || !village::villager(types::base(a->getTypeName()))))a=nullptr;
    if(!a && entityTarget(t)){if(motion)*motion={};return;}
    auto resolve=[&](std::optional<Target> target,bool bed)->std::optional<LinkEnd>{
        if(!target || target->dim!=t.dim || entityTarget(*target))return {};
        BlockPos pos{target->x,target->y,target->z};
        Block const* resolved=nullptr;
        if(bed){
            auto pillow=village::resolveBed(region,pos,resolved);
            if(!pillow)return {};
            pos=*pillow;
        }else{
            if(!region.getChunkAt(pos))return {};
            resolved=&region.getBlock(pos);
            if(!village::work(types::base(resolved->getTypeName())))return {};
        }
        Target key{t.dim,pos.x,pos.y,pos.z};
        if(bed && drawnBed)*drawnBed=key;
        return LinkEnd{key,siteOutline(region,pos,*resolved,bed,canvas.eye)};
    };
    auto station=resolve(sample.sites.job,false);
    auto pillow=resolve(sample.sites.bed,true);
    paintLinks(canvas,sample,a,motion,station,pillow);
}
// A centre on the selected pillow is already visible. When inspecting V2
// or a workstation, use the same pillow geometry and user colour for a
// confirmed V1 landmark, without adding another link, crown or actor.
inline bool centrePillow(VillageCanvas& canvas,ExtraMark const& m,int dim,BlockSource& region,
                         std::optional<Target> drawnBed,Layout const& style){
    if(m.id!=22)return false;
    auto same=[&](BlockPos p){return drawnBed && *drawnBed==Target{dim,p.x,p.y,p.z};};
    BlockPos p{m.x,m.y,m.z};
    if(same(p))return true;
    bool confirmed=m.rgb==extra::centreOnChiefBed;
    if(!confirmed && (!drawnBed || drawnBed->dim!=dim || drawnBed->y!=m.y ||
       std::abs(int64_t(drawnBed->x)-m.x)+std::abs(int64_t(drawnBed->z)-m.z)!=1))return false;
    Block const* block=nullptr;
    auto head=village::resolveBed(region,p,block);
    if(!head)return confirmed; // removed or unloaded since the last claim sample
    if(same(*head) || OverlaySight::claimed(Target{dim,head->x,head->y,head->z}))return true;
    if(!confirmed)return false;
    auto bounds=siteOutline(region,*head,*block,true,canvas.eye);
    if(!OverlaySight::point(OverlayKind::Bed,canvas.eye,OverlaySight::middle(bounds.min,bounds.max),true))return false;
    canvas.mesh.box(bounds.min,bounds.max,linkWeight(style.villageWidth).frame);
    canvas.submit(style.chiefBedColor,canvas.mesh.count);
    return true;
}
} // namespace peek::camera
