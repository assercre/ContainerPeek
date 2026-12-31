#pragma once
#include "HsaRead.h"
#include "SpecialFocus.h"
#include <memory>

namespace peek::hsa {
// Reject a whole camera-relative box only if it lies outside the same
// projection plane. Keep boxes that cross the eye or cover the viewport.
struct ViewPlanes {
    std::array<Vec3,5> planes;
    explicit ViewPlanes(auto const& c){
        auto f=c.mesh.forward;
        planes[0]=f;
        auto sides=[&](int i,Vec3 axis,float size){
            // Match VillageCanvas::quad's 10 pixel clip padding, plus
            // headroom for the selected corner and float rounding.
            float k=(size*.5f+14.f*c.pixel)/c.focal;
            planes[i]={k*f.x+axis.x,k*f.y+axis.y,k*f.z+axis.z};
            planes[i+1]={k*f.x-axis.x,k*f.y-axis.y,k*f.z-axis.z};
        };
        sides(1,c.mesh.right,c.w);sides(3,c.mesh.up,c.h);
    }
    bool sees(Vec3 lo,Vec3 hi)const{
        float limit=.05f;
        for(auto n:planes){
            float farthest=n.x*(n.x<0?lo.x:hi.x)+n.y*(n.y<0?lo.y:hi.y)+n.z*(n.z<0?lo.z:hi.z);
            if(farthest<limit)return false;
            limit=-.001f;
        }
        return true;
    }
};
struct Panel {
    std::mutex guard;
    bool offered=false,carried=false,extended=false;
    std::atomic_bool active=false;
    int serial=0;
    int64_t owner=0;
    Request query;
    Center origin;
    Clock::time_point started{},arrived{},heartbeat{},nextLocal{},nextSend{},lastSent{};
    std::shared_ptr<Snapshot const> latest;
    // Only the HUD thread owns the render cache.
    int page=0,shownSerial=0;
    std::shared_ptr<Snapshot const> displayed;
    FocusOptions filter;
    loc::Lang language{};
    std::vector<Spot> points;
    std::vector<Box> boxes,columns;
    std::vector<std::string> labels;
    std::array<std::string,5> rows{};
    int focused=-1,previousPage=-1,previousPer=3,details=2;
    void clear(bool leaving=false){
        std::lock_guard lock(guard);
        active=false;latest.reset();query={};
        if(leaving){offered=extended=false;nextLocal={};}
    }
    void disable(){
        bool send=false;
        {
            std::lock_guard lock(guard);
            send=offered && query.serial;
            active=false;latest.reset();query={};
        }
        if(send)script::sendInterest("H 0");
    }
    void receive(std::string_view data){
        std::unique_lock lock(guard);
        if(data=="?s" || data=="?s2"){
            if(data=="?s2")extended=true;
            if(!offered){offered=true;latest.reset();nextSend={};}
            return;
        }
        if(!offered || !query.serial)return;
        auto q=query;auto at=origin;
        lock.unlock();
        auto sample=Snapshot::unpack(data,q,at);
        if(!sample)return;
        lock.lock();
        if(!offered || query!=q || origin!=at)return;
        if(!latest || *latest!=*sample)latest=std::make_shared<Snapshot>(std::move(*sample));
        arrived=Clock::now();carried=false;
    }
    void local(Level& level){
        if(!active.load(std::memory_order_relaxed))return;
        auto now=Clock::now();
        Request q;Center center;int64_t id;
        {
            std::lock_guard lock(guard);
            if(offered || !query.serial || now<nextLocal || now-heartbeat>1800ms)return;
            nextLocal=now+1200ms;q=query;center=origin;id=owner;
        }
        auto* p=level.getPlayer(ActorUniqueID{id});
        if(!p)level.forEachPlayer([&](Player& other){
            if(other.mIsHostingPlayer)p=&other;
            return !p;
        });
        if(!p || !p->isAlive() || playerCenter(*p)!=center)return;
        auto sample=collect(*p,center,q);
        std::lock_guard lock(guard);
        if(offered || q!=query || center!=origin || id!=owner)return;
        if(!latest || *latest!=sample)latest=std::make_shared<Snapshot>(std::move(sample));
        arrived=now;carried=false;
    }
    void cache(std::shared_ptr<Snapshot const> const& sample,Layout const& l,int seq){
        if(displayed==sample && filter==l.focus && language==l.language && shownSerial==seq)return;
        if(shownSerial!=seq || filter!=l.focus)page=0;
        displayed=sample;filter=l.focus;language=l.language;shownSerial=seq;
        points.clear();boxes.clear();columns.clear();labels.clear();focused=previousPage=-1;
        for(auto& p:sample->points)if(visible(p.kind,filter))points.push_back(p);
        if(filter.hsaBounds)for(auto& b:sample->boxes)if(visible(b.kind,filter))boxes.push_back(b);
        std::sort(points.begin(),points.end(),[](Spot const& a,Spot const& b){
            return std::tie(a.kind,a.at.x,a.at.z,a.at.y)<std::tie(b.kind,b.at.x,b.at.z,b.at.y);
        });
        for(auto& p:points){
            auto range=column(p,sample->boxes);
            columns.push_back(range);
            auto label=loc::text(titles[int(p.kind)],language)+"   "+coordinates(p.at);
            if(range.lo.y!=p.at.y)label+="  ·  Y "+std::to_string(range.lo.y)+"–"+std::to_string(p.at.y);
            if(p.kind==Kind::Outpost && p.at.y==316)label+="  ·  "+loc::text("高空登记",language);
            if(p.count>1)label+="  ×"+std::to_string(p.count);
            labels.push_back(std::move(label));
        }
    }
    int select(Sight const& sight)const{
        int index=-1;double best=1e30;
        for(int i=0;i<int(points.size());++i){
            double score=columnRank(columns[i],sight);
            if(score<best){index=i;best=score;}
        }
        return index;
    }
    void paint(MinecraftUIRenderContext& ui,Sight const& sight,Layout const& l,float w,float h,float pixel,int chosen){
        if(points.empty() && boxes.empty())return;
        auto c=camera::focusCanvas(ui,sight,w,h,pixel);
        ViewPlanes view(c);
        auto relative=[&](Pos p){return Vec3{p.x-c.eye.x,p.y-c.eye.y,p.z-c.eye.z};};
        auto upper=[&](Pos p){auto a=relative(p);return Vec3{a.x+1,a.y+1,a.z+1};};
        std::array<bool,Snapshot::pointLimit> seen;
        std::array<bool,Snapshot::boxLimit> bounds;
        unsigned strokes=0;
        for(size_t i=0;i<points.size();++i){
            auto lo=relative(columns[i].lo),hi=upper(columns[i].hi);
            auto target=camera::OverlaySight::middle(lo,hi);
            target.y=std::clamp(0.f,lo.y+.5f,hi.y-.5f);
            seen[i]=view.sees(lo,hi) &&
                camera::OverlaySight::point(OverlayKind::Spawn,c.eye,target,true,true);
            if(seen[i])strokes+=l.focus.hsaCorner?13:12;
        }
        for(size_t i=0;i<boxes.size();++i){
            bounds[i]=camera::OverlaySight::enabled(OverlayKind::Structure) && view.sees(relative(boxes[i].lo),upper(boxes[i].hi));
            if(bounds[i])strokes+=12;
        }
        if(!strokes)return;
        camera::VillageBatch batch(ui,std::max(camera::VillageBatch::capacity,strokes*4));
        if(batch.usable())c.batch=&batch;
        c.lightFrames=true;
        auto width=std::min(2.5f,linkWeight(l.villageWidth).frame);
        // With no compatible render material, never rasterize hundreds of
        // long sloping edges as individual UI rectangles.
        if(c.batch)for(size_t i=0;i<boxes.size();++i)if(bounds[i]){
            auto const& b=boxes[i];
            camera::OverlaySight::bounds(OverlayKind::Structure,c.mesh,c.eye,relative(b.lo),upper(b.hi),1.f,512.f);
            c.submit(l.frameColor(Preferences::StructureFrame),c.mesh.count);
        }
        auto draw=[&](int i){
            auto const& point=points[i];
            c.mesh.box(relative(columns[i].lo),upper(columns[i].hi),width+(i==chosen?1.f:0.f),512.f);
            c.submit(l.frameColor(Preferences::HsaFrame+int(point.kind),color(point.kind)),c.mesh.count);
        };
        if(c.batch)for(int i=0;i<int(points.size());++i)if(i!=chosen && seen[i])draw(i);
        if(chosen>=0 && seen[chosen])draw(chosen);
        if(l.focus.hsaCorner)for(int i=0;i<int(points.size());++i)if(seen[i] && (i==chosen || c.batch)){
            auto a=relative(columns[i].lo);
            c.mesh.segment(a,{a.x,upper(columns[i].hi).y,a.z},width+(i==chosen?2.f:1.f));
            c.submit(l.frameColor(Preferences::CornerFrame),c.mesh.count);
        }
        c.flush();
    }
    // Return true when a visible coordinate list owns the paging keys.
    bool frame(MinecraftUIRenderContext& ui,Player& p,Sight const& sight,Layout const& l,
               float w,float h,float pixel,Clock::time_point now,int offset,bool inspect,unsigned paging,
               std::array<float,4>* bounds=nullptr){
        if(bounds)*bounds={};
        auto at=playerCenter(p);
        if(!at || at->dim!=sight.dim || !(w>0 && h>0)){clear();return false;}
        auto id=p.getOrCreateUniqueID().rawID;
        std::unique_lock lock(guard);
        Request wanted{query.serial,l.focus.hsaNear?1:2,true,extended};
        if(!query.serial || query!=wanted || origin!=*at || owner!=id){
            bool step=query.serial && wanted==query && owner==id && origin.dim==at->dim &&
                      std::abs(at->x-origin.x)<=1 && std::abs(at->z-origin.z)<=1;
            auto prior=std::move(latest);
            carried=false;
            if(step && prior && now-arrived<1800ms){
                auto kept=prior->overlap(*at,wanted.radius);
                if(!kept.points.empty() || !kept.boxes.empty()){
                    latest=std::make_shared<Snapshot>(std::move(kept));carried=true;
                }
            }
            serial=serial==INT_MAX?1:serial+1;
            wanted.serial=serial;query=wanted;origin=*at;owner=id;
            nextSend=step?lastSent+150ms:Clock::time_point{};
            if(!step)started=now;
            active=true;
        }
        heartbeat=now;
        bool send=offered && now>=nextSend;
        if(send){lastSent=now;nextSend=now+1s;}
        auto elapsed=now-started;
        auto sample=now-arrived<(carried?1800ms:3500ms)?latest:nullptr;
        bool remote=offered;
        lock.unlock();
        if(send)script::sendInterest(wanted.wire());
        bool text=l.focus.hsaInfo && offset>=0 && w>=120 && h>=120 && h>=90+offset*14;
        auto tr=[&](char const* value){return loc::text(value,l.language);};
        if(!sample){
            displayed.reset();
            if(text && elapsed>3s && (elapsed<7s || inspect))
                village::Watch::show(ui,w,h,{"HSA · "+tr(remote?"等待结构数据":"等待世界数据或配套服务端")},1,offset,bounds);
            return false;
        }
        cache(sample,l,wanted.serial);
        auto chosen=select(sight);
        paint(ui,sight,l,w,h,pixel,chosen);
        if(!text)return false;
        if(chosen<0){
            if(inspect || elapsed<3s)
                village::Watch::show(ui,w,h,{"HSA · "+tr(sample->partial?"已加载区域未发现点位":"附近未发现点位")},1,offset,bounds);
            return false;
        }
        int available=std::clamp(int((h-55.f-14*offset)/16),2,4);
        int per=available-1;
        if(previousPer!=per){
            page=page*previousPer/per;
            previousPer=per;previousPage=-1;
        }
        int pages=(int(points.size())+per-1)/per;
        bool list=inspect;
        page=std::min(page,pages-1);
        if(list && (paging&6))page+=paging&2?-1:1;
        page=(page+pages)%pages;
        int view=list?page:-1;
        if(previousPage!=view || (!list && focused!=chosen)){
            previousPage=view;focused=chosen;
            rows[0]=std::string(list && pages>1?"> HSA  ":"HSA  ")+std::to_string(points.size())+"  ·  X   Y   Z";
            if(sample->partial)rows[0]+="  ·  "+tr("局部");
            if(list){
                rows[0]+="    "+std::to_string(page+1)+"/"+std::to_string(pages);
                for(int i=0;i<per && page*per+i<int(labels.size());++i)rows[i+1]=labels[page*per+i];
            }else{
                rows[1]=labels[chosen];details=2;
                auto spot=points[chosen];
                if(spot.kind!=Kind::Other)rows[details++]=tr(species[int(spot.kind)]);
                if(auto b=boundary(spot,boxes))
                    rows[details++]=coordinates(b->lo)+"  →  "+coordinates(b->hi);
            }
        }
        village::Watch::show(ui,w,h,rows,list?1+std::min(per,int(labels.size())-page*per):std::min(available,details),offset,bounds);
        return list && pages>1;
    }
};
}
