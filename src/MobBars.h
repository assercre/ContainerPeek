#pragma once
#include "ToolOptions.h"
#include <algorithm>
#include <array>
#include <functional>
#include <unordered_map>
#include <vector>

// Called on the gameplay HUD, before the first crosshair-target early return.
// Only runtime IDs, visibility and value snapshots survive a frame.
namespace peek::camera {
class MobBars {
    using Time=Clock::time_point;
    struct Entry {
        Vec3 eye{},head{},lastPosition{};
        float height=0;
        Time recheck{};
        bool named=false,visible=false;
        uint64_t drawn=0;
        unsigned seen=0;
    };
    struct Candidate {uint64_t id;float range2;};
    struct Area {
        float x,y,unit;
        bool overlaps(Area other,float gap)const{
            return x<other.x+32*other.unit+gap && other.x<x+32*unit+gap &&
                   y<other.y+5*other.unit+gap && other.y<y+5*unit+gap;
        }
    };
    struct Projected {Entry* body;Vec3 head;Area area;float fraction;size_t rank;};
    std::unordered_map<uint64_t,Entry> bodies;
    std::vector<Candidate> order;
    unsigned epoch=0,world=0;
    uint64_t serial=0;
    int dimension=0,lastRadius=0;
    Vec3 lastEye{};
    Time nextScan{};
    size_t cursor=0,retryCursor=0;

    static bool living(Actor const& a,int dim){
        return !a.mRemoved && a.hasRuntimeID() && a.isInWorld() && !a.isPlayer() &&
               a.hasType(ActorType::Mob) && int(a.getDimensionId())==dim && a.isAlive() &&
               !a.isInvisible();
    }
    void scan(LocalPlayer& player,Time now,Vec3 eye,int radius){
        ++epoch;
        order.clear();
        lastEye=eye;lastRadius=radius;
        // A small margin covers motion between scans. Apply the exact
        // distance again to the interpolated head before projecting it.
        float outer=float(radius+5);
        for(auto* a:player.getLevel().getRuntimeActorList()){
            if(!a || a==&player || !living(*a,dimension))continue;
            auto pos=a->getPosition();
            float d=squared(eye,pos);
            if(!(d<=outer*outer) || types::base(a->getTypeName())=="armor_stand")continue;
            auto key=a->getRuntimeID().rawID;
            auto& b=bodies[key];
            if(b.seen==epoch)continue;
            b.seen=epoch;
            b.lastPosition=pos;
            b.named=!a->getNameTag().empty();
            order.push_back({key,d});
        }
        std::sort(order.begin(),order.end(),[](Candidate a,Candidate b){
            return a.range2==b.range2?a.id<b.id:a.range2<b.range2;
        });
        std::erase_if(bodies,[this](auto const& x){return x.second.seen!=epoch;});
        if(cursor>=order.size())cursor=0;
        nextScan=now+std::chrono::milliseconds(125);
    }
    static float squared(Vec3 const& a,Vec3 const& b){
        float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
        return x*x+y*y+z*z;
    }
    static bool clearPath(BlockSource& region,LocalPlayer& player,Vec3 eye,Vec3 head){
        // Clip from the actual camera, including third person and detached views.
        float range=std::sqrt(squared(eye,head));
        if(!(range>.05f && range<1024.f))return false;
        // Bedrock invokes this callback when a ray reaches a block. Keep
        // the camera collision shape test, even with an unobstructed target.
        static const std::function<bool(BlockSource const&,Block const&,bool)> checkBlock =
            [](BlockSource const&,Block const&,bool){return true;};
        auto hit=region.clip(eye,head,false,ShapeType::CollisionForCamera,int(range*2)+4,
                             false,false,&player,checkBlock,false);
        return hit.mType!=HitResultType::Tile;
    }
    static void paint(VillageCanvas& c,Area area,float fraction){
        auto [left,y,unit]=area;
        float life=std::clamp(std::round(30.f*unit*fraction/c.pixel)*c.pixel,c.pixel,30.f*unit);
        auto box=[&](float l,float t,float w,float h,unsigned color){
            c.ui.fillRectangle(RectangleArea{l,l+w,t,t+h},mce::Color(color),1.f);
        };
        box(left,y,32*unit,5*unit,0x241b20);
        if(life<30*unit)box(left+unit,y+unit,30*unit,3*unit,0x583940);
        box(left+unit,y+unit,life,3*unit,0xbe2835);
        box(left+unit,y+unit,life,unit,0xff7161);
    }
public:
    void reset(){
        if(barTracking.load(std::memory_order_relaxed))barTracking=false;
        if(!bodies.empty()){bodies.clear();order.clear();}
        cursor=retryCursor=0;nextScan={};
    }
    bool shown(uint64_t id)const{
        auto it=bodies.find(id);
        return it!=bodies.end() && it->second.drawn==serial;
    }
    void draw(MinecraftUIRenderContext& ui,LocalPlayer& player,Sight const& sight,
              float w,float h,float pixel,Time now,unsigned generation,extra::Tools const& tools){
        ++serial; // no walk through the full map to clear last frame's flags
        if(generation!=world || sight.dim!=dimension){
            reset();world=generation;dimension=sight.dim;
        }
        if(!barTracking.load(std::memory_order_relaxed)){
            reset();barTracking=true;return;
        }
        Rendered shot;
        {std::lock_guard guard(frameMutex);shot=frame;}
        if(!(w>32 && h>32 && shot.owner==&ui.mClient &&
             now-shot.when<std::chrono::milliseconds(200) && distance(shot.eye,sight.eye)<12. &&
             std::abs(length(shot.forward)-1)<.001 && std::abs(length(shot.right)-1)<.02 &&
             std::abs(length(shot.up)-1)<.02 && shot.zoom>.1f && shot.zoom<20.f)){
            return;
        }
        auto c=VillageCanvas::create(ui,sight,w,h,pixel,shot);
        int radius=std::clamp(tools.barRange,8,64);
        int limit=std::clamp(tools.barLimit,4,128);
        float size=std::clamp(tools.barScale,50,200)*.01f;
        if(now>=nextScan || radius!=lastRadius || squared(lastEye,c.eye)>16.f)scan(player,now,c.eye,radius);
        auto& level=player.getLevel();
        auto& region=player.getDimensionBlockSource();
        // Reserve a screen location only after projecting a real entity. The
        // targeted mob wins collisions, then nearer ones in stable ID order.
        // No raw actor pointer survives this pass.
        std::array<Projected,128> pending;
        int count=0,probes=10;
        auto probe=[&](Projected const& p){
            auto& b=*p.body;
            if(now<b.recheck)return false;
            b.eye=c.eye;b.head=p.head;
            b.visible=clearPath(region,player,c.eye,p.head);
            b.recheck=now+std::chrono::milliseconds(100);
            --probes;
            return true;
        };
        auto focus=sight.direct && entityTarget(*sight.direct)?runtimeId(*sight.direct):uint64_t{};
        if(focus && !bodies.contains(focus))focus=0;
        auto overlaps=[&](Area area){
            return tools.barAvoid && std::any_of(pending.begin(),pending.begin()+count,
                [&](Projected const& other){return area.overlaps(other.area,c.pixel);});
        };
        auto project=[&](Vec3 relative,bool named,Area& area){
            float depth=VillageStroke::dot(relative,c.mesh.forward);
            if(!(depth>.055f && VillageStroke::dot(relative,relative)<=radius*radius))return false;
            float proj=c.focal/depth;
            float x=w*.5f+VillageStroke::dot(relative,c.mesh.right)*proj;
            float top=h*.5f-VillageStroke::dot(relative,c.mesh.up)*proj;
            if(named)top-=std::clamp(.32f*proj,6.f,16.f);
            float scale=std::clamp(h/320.f,.65f,1.5f)*std::clamp(11.f/depth,.5f,1.f);
            float unit=c.pixel*std::max(1.f,std::round(scale*size/c.pixel));
            if(!(x>=0 && x<=w && w>32*unit && top>=8*unit && top<=h))return false;
            area={std::clamp(c.pixel*std::round((x-16.f*unit)/c.pixel),0.f,w-32.f*unit),
                  c.pixel*std::floor((top-8.f*unit)/c.pixel),unit};
            return true;
        };
        for(size_t j=0;j<order.size()+bool(focus) && count<limit;++j){
            auto id=focus && !j?focus:order[j-bool(focus)].id;
            if(j && focus && id==focus)continue;
            auto& b=bodies.find(id)->second;
            // Cull distant, off-screen bodies before touching the live actor.
            // The scan refreshes positions even if the camera has not moved.
            Vec3 approx{b.lastPosition.x-c.eye.x,b.lastPosition.y-c.eye.y,b.lastPosition.z-c.eye.z};
            if(approx.x*approx.x+approx.z*approx.z>(radius+1.5f)*(radius+1.5f))continue;
            float z=VillageStroke::dot(approx,c.mesh.forward);
            float pad=4.f;
            float extent=(std::max(z,0.f)+pad)/(2*c.focal);
            if(z < -pad || std::abs(VillageStroke::dot(approx,c.mesh.right)) > extent*w+pad ||
               std::abs(VillageStroke::dot(approx,c.mesh.up)) > extent*h+pad)continue;
            // A wall hit cannot paint until the next probe. Do not refetch
            // that mob or its bounding box on each intervening frame.
            if(!b.visible && now<b.recheck && squared(b.eye,c.eye)<=1.f && id!=focus)continue;
            // If the previous position still projects into a reserved area,
            // skip the SDK entirely until the next scan refreshes position.
            Area area;
            if(count && tools.barAvoid && b.height>0 && id!=focus){
                approx.y+=b.height;
                if(project(approx,b.named,area) && overlaps(area))continue;
            }
            auto* a=level.getRuntimeEntity(ActorRuntimeID{id},false);
            if(!a || !living(*a,dimension) || a->getRuntimeID().rawID!=id){
                b.visible=false;b.recheck={};continue;
            }
            auto const& bounds=a->getAABB();
            auto current=a->getPosition(),smooth=a->getInterpolatedPosition(c.alpha);
            b.lastPosition=current;
            b.height=bounds.max.y-current.y;
            Vec3 shift{smooth.x-current.x,smooth.y-current.y,smooth.z-current.z};
            if(!(VillageStroke::dot(shift,shift)<=4.f))shift=Vec3{0,0,0};
            Vec3 head{(bounds.min.x+bounds.max.x)*.5f+shift.x,bounds.max.y+shift.y,
                      (bounds.min.z+bounds.max.z)*.5f+shift.z};
            Vec3 relative{head.x-c.eye.x,head.y-c.eye.y,head.z-c.eye.z};
            if(!project(relative,b.named,area) || overlaps(area))continue;
            head.y-=std::clamp((bounds.max.y-bounds.min.y)*.12f,.01f,.24f);
            if(squared(c.eye,b.eye)>1.f || squared(head,b.head)>1.f){
                b.visible=false;b.recheck={};
            }
            // Recheck the obscured state after a long gap, including when
            // returning from a menu or turning back toward an old target.
            if(now>b.recheck+std::chrono::milliseconds(400))b.visible=false;
            Health hp{a->getHealth(),a->getMaxHealth()};
            if(!hp.valid() || !hp.current)continue;
            Projected entry{&b,head,area,hp.fraction(),j};
            if(tools.barAvoid && !b.visible && b.recheck!=Time{}){
                // A known wall hit must not evict the visible bar behind
                // the same screen position on every retry. Spend at most
                // two of this frame's rays on these retries before packing.
                if(probes<=8 || (id!=focus && j<retryCursor) || !probe(entry))continue;
                retryCursor=j+1;
                if(!b.visible)continue;
            }
            pending[count++]=entry;
        }
        if(probes>8)retryCursor=0;
        // Rotate probes independently of paint order so the nearest bars
        // never flicker behind their neighbours when the probe budget wraps.
        if(count && focus && pending[0].body==&bodies.at(focus))probe(pending[0]);
        // Resume at the distance rank, not the compacted index. Entries
        // clipped on the last frame may be absent from this frame's queue.
        int start=0;
        while(start<count && pending[start].rank<cursor)++start;
        for(int j=0;j<count && probes;++j){
            auto const& candidate=pending[(start+j)%count];
            if(probe(candidate))cursor=candidate.rank+1;
        }
        for(int i=0;i<count;++i){
            auto& p=pending[i];
            if(!p.body->visible)continue;
            paint(c,p.area,p.fraction);
            c.marks|=4u;
            p.body->drawn=serial;
        }
        c.flush();
    }
};
} // namespace peek::camera
