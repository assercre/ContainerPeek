#pragma once
#include <unordered_map>
#include <vector>

// Called on the gameplay HUD, before the first crosshair-target early return.
// Only runtime IDs, visibility and value snapshots survive a frame.
namespace peek::camera {
class MobBars {
    using Time=Clock::time_point;
    struct Entry {
        Vec3 eye{},head{},lastPosition{};
        Time recheck{};
        bool named=false,visible=false,drawn=false;
        unsigned seen=0;
    };
    std::unordered_map<uint64_t,Entry> bodies;
    std::vector<uint64_t> order;
    unsigned epoch=0,world=0;
    int dimension=0;
    Time nextScan{};
    size_t cursor=0;

    static bool living(Actor const& a,int dim){
        return !a.mRemoved && a.hasRuntimeID() && a.isInWorld() && !a.isPlayer() &&
               a.hasType(ActorType::Mob) && int(a.getDimensionId())==dim && a.isAlive() &&
               !a.isInvisible();
    }
    void scan(LocalPlayer& player,Time now){
        ++epoch;
        order.clear();
        for(auto* a:player.getLevel().getRuntimeActorList()){
            if(!a || a==&player || !living(*a,dimension) ||
               types::base(a->getTypeName())=="armor_stand")continue;
            auto key=a->getRuntimeID().rawID;
            auto& b=bodies[key];
            if(b.seen==epoch)continue;
            b.seen=epoch;
            b.lastPosition=a->getPosition();
            b.named=!a->getNameTag().empty();
            order.push_back(key);
        }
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
        auto hit=region.clip(eye,head,false,ShapeType::CollisionForCamera,int(range*2)+4,
                             false,false,&player,{},false);
        return hit.mType!=HitResultType::Tile;
    }
    static void paint(VillageCanvas& c,float x,float top,float unit,float fraction){
        float left=std::clamp(c.pixel*std::round((x-16.f*unit)/c.pixel),0.f,c.w-32.f*unit);
        float y=c.pixel*std::floor((top-8.f*unit)/c.pixel);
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
        cursor=0;nextScan={};
    }
    bool shown(uint64_t id)const{
        auto it=bodies.find(id);
        return it!=bodies.end() && it->second.drawn;
    }
    void draw(MinecraftUIRenderContext& ui,LocalPlayer& player,Sight const& sight,
              float w,float h,float pixel,Time now,unsigned generation){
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
            for(auto& [id,b]:bodies)b.drawn=false;
            return;
        }
        auto c=VillageCanvas::create(ui,sight,w,h,pixel,shot);
        if(now>=nextScan)scan(player,now);
        auto& level=player.getLevel();
        auto& region=player.getDimensionBlockSource();
        // Spread occlusion queries across frames. Rotate from the last probe
        // so a large pen cannot starve the animals at the back of the list.
        int probes=10;
        size_t start=cursor;
        for(size_t j=0;j<order.size();++j){
            size_t index=(start+j)%order.size();
            auto id=order[index];
            auto& b=bodies.find(id)->second;
            b.drawn=false;
            // Cull distant, off-screen bodies before touching the live actor.
            // The scan refreshes positions even if the camera has not moved.
            Vec3 approx{b.lastPosition.x-c.eye.x,b.lastPosition.y-c.eye.y,b.lastPosition.z-c.eye.z};
            float z=VillageStroke::dot(approx,c.mesh.forward);
            float pad=4.f;
            if(z < -pad || std::abs(VillageStroke::dot(approx,c.mesh.right)) >
                           (std::max(z,0.f)+pad)*w/(2*c.focal)+pad)continue;
            auto* a=level.getRuntimeEntity(ActorRuntimeID{id},false);
            if(!a || !living(*a,dimension) || a->getRuntimeID().rawID!=id){
                b.visible=false;b.recheck={};continue;
            }
            auto const& bounds=a->getAABB();
            auto current=a->getPosition(),smooth=a->getInterpolatedPosition(c.alpha);
            b.lastPosition=current;
            Vec3 shift{smooth.x-current.x,smooth.y-current.y,smooth.z-current.z};
            if(!(VillageStroke::dot(shift,shift)<=4.f))shift=Vec3{0,0,0};
            Vec3 head{(bounds.min.x+bounds.max.x)*.5f+shift.x,bounds.max.y+shift.y,
                      (bounds.min.z+bounds.max.z)*.5f+shift.z};
            Vec3 relative{head.x-c.eye.x,head.y-c.eye.y,head.z-c.eye.z};
            float depth=VillageStroke::dot(relative,c.mesh.forward);
            if(!(depth>.055f))continue;
            float proj=c.focal/depth;
            float x=w*.5f+VillageStroke::dot(relative,c.mesh.right)*proj;
            float top=h*.5f-VillageStroke::dot(relative,c.mesh.up)*proj;
            if(b.named)top-=std::clamp(.32f*proj,6.f,16.f);
            float scale=std::clamp(h/320.f,.65f,1.5f)*std::clamp(11.f/depth,.5f,1.f);
            float unit=c.pixel*std::max(1.f,std::round(scale/c.pixel));
            if(!(x>=0 && x<=w && w>32*unit && top>=8*unit && top<=h))continue;
            head.y-=std::clamp((bounds.max.y-bounds.min.y)*.12f,.01f,.24f);
            if(squared(c.eye,b.eye)>1.f || squared(head,b.head)>1.f){
                b.visible=false;b.recheck={};
            }
            // Recheck the obscured state after a long gap, including when
            // returning from a menu or turning back toward an old target.
            if(now>b.recheck+std::chrono::milliseconds(400))b.visible=false;
            if(probes && now>=b.recheck){
                --probes;cursor=(index+1)%order.size();
                b.eye=c.eye;b.head=head;
                b.visible=clearPath(region,player,c.eye,head);
                b.recheck=now+std::chrono::milliseconds(100);
            }
            if(!b.visible)continue;
            Health hp{a->getHealth(),a->getMaxHealth()};
            if(!hp.valid() || !hp.current)continue;
            paint(c,x,top,unit,hp.fraction());
            c.marks|=4u;
            b.drawn=true;
        }
        c.flush();
    }
};
} // namespace peek::camera
