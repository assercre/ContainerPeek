// Exercise the live overlay against an in-memory level and a fill recorder.
// No selected entity, server connection, world file, or running game required.
#include "../src/CameraRay.h"
#include <cassert>
#include <atomic>
#include <iostream>
#include <mutex>
#include <vector>
#include <unordered_map>
using namespace peek;
using namespace std::chrono_literals;
struct Vec3 {float x{},y{},z{};};
struct AABB {Vec3 min,max;};
struct ActorRuntimeID {uint64_t rawID;};
enum class ActorCategory {Mob};
enum class ShapeType {CollisionForCamera};
enum class HitResultType {Miss,Tile};
struct HitResult {HitResultType mType;};
struct RuntimeIDComponent {};
struct Actor {
    uint64_t id=1; float x=0,z=-10;
    int hp=12,maxHp=20,dim=0;
    bool mRemoved=false,invisible=false,dead=false,player=false,mob=true;
    std::string type="minecraft:cow",name;
    template<class T> bool tryGetComponent()const{return id>0;}
    bool isInWorld()const{return !mRemoved;}
    bool isPlayer()const{return player;}
    Actor const& getEntityContext()const{return *this;}
    bool hasCategory(ActorCategory)const{return mob;}
    bool isAlive()const{return !dead;}
    bool isInvisible()const{return invisible;}
    int getDimensionId()const{return dim;}
    std::string const& getTypeName()const{return type;}
    std::string const& getNameTag()const{return name;}
    ActorRuntimeID getRuntimeID()const{return {id};}
    AABB getAABB()const{return {{x-.3f,0,z-.3f},{x+.3f,2,z+.3f}};}
    Vec3 getPosition()const{return {x,0,z};}
    Vec3 getInterpolatedPosition(float)const{return getPosition();}
    int getHealth()const{return hp;}
    int getMaxHealth()const{return maxHp;}
};
struct ActorAttribute {static int getHealth(Actor const& a){return a.getHealth();}};
struct Level {
    int scans=0;
    std::unordered_map<uint64_t,Actor*> byId;
    std::vector<Actor*> getRuntimeActorList(){
        ++scans;std::vector<Actor*> list{nullptr};
        for(auto const& v:byId)list.push_back(v.second);
        if(!byId.empty())list.push_back(byId.begin()->second);
        return list;
    }
    Actor* getRuntimeEntity(ActorRuntimeID id,bool){
        auto it=byId.find(id.rawID);
        return it==byId.end()?nullptr:it->second;
    }
};
struct BlockSource {
    bool wall=false;
    int probes=0;
    HitResult clip(Vec3,Vec3,bool,ShapeType,int,bool,bool,Actor*,std::nullptr_t,bool){
        ++probes;
        return {wall?HitResultType::Tile:HitResultType::Miss};
    }
};
struct LocalPlayer:Actor {
    Level level;BlockSource region;
    Level& getLevel(){return level;}
    BlockSource& getDimensionBlockSource(){return region;}
};
struct IClientInstance{};
struct HashedString {std::string text;};
namespace mce {struct Color{
    unsigned rgb=0;
    Color(unsigned v):rgb(v){}
    Color(float,float,float,float){}
};}
struct RectangleArea {float left,right,top,bottom;};
struct MinecraftUIRenderContext{
    IClientInstance mClient;
    std::vector<RectangleArea> life;
    int flushes=0;
    void fillRectangle(RectangleArea r,mce::Color c,float){
        assert(r.left>=0 && r.right<=640 && r.left<r.right);
        assert(r.top>=0 && r.bottom<=320 && r.top<r.bottom);
        if(c.rgb==0xbe2835)life.push_back(r);
    }
    void flushImages(mce::Color,float,HashedString s){assert(s.text=="ui_fillColor");++flushes;}
};
namespace peek::camera {
    Vec3 vector3(Point p){return {float(p[0]),float(p[1]),float(p[2])};}
    struct Rendered {
        IClientInstance const* owner{};
        Point eye{},forward{};
        Clock::time_point when{};
        Point right{},up{};
        float zoom{},alpha=1;
    };
    inline Rendered frame;
    inline std::atomic_bool barTracking=false;
    inline std::mutex frameMutex;
}
#include "../src/VillageCanvas.h"
#include "../src/MobBars.h"
int main(){
    using namespace peek::camera;
    MobBars bars;
    LocalPlayer p;
    MinecraftUIRenderContext ui;
    auto t=Clock::now();
    auto ray=sightLine(0,std::nullopt,{0,1.5,0},{0,0,-1},6);
    assert(!ray.direct);
    frame={&ui.mClient,ray.eye,ray.direction,t,{-1,0,0},{0,1,0},1.f,.5f};
    unsigned world=1;
    auto step=[&](int ms,bool fresh=true){
        auto now=t+std::chrono::milliseconds(ms);
        if(fresh)frame.when=now;
        ui.life.clear();ui.flushes=0;p.region.probes=0;
        bars.draw(ui,p,ray,640,320,.25f,now,world);
        assert(p.region.probes<=10 && ui.flushes==int(!ui.life.empty()));
        return ui.life.size();
    };
    extra::Tools tools;
    assert(!tools.overheadHealth);
    for(bool active:{false,true})for(bool priority:{false,true})for(bool lamium:{false,true})
    for(bool allowed:{false,true})for(bool shown:{false,true}){
        tools.overheadHealth=active;tools.preferPreviewHealth=priority;
        assert(tools.previewHealth(allowed,lamium,shown)==(allowed && (!lamium || priority) && !(active && shown)));
    }
    std::vector<Actor> mobs(17);
    for(size_t i=0;i<mobs.size();++i){
        auto& a=mobs[i];a.id=i+1;p.level.byId[a.id]=&a;
    }
    mobs[1].x=-4;mobs[1].name="Molly";mobs[1].hp=20;
    mobs[2].invisible=true;mobs[3].mRemoved=true;
    mobs[4].dead=true;mobs[5].player=true;mobs[6].type="minecraft:armor_stand";
    mobs[7].dim=1;mobs[8].hp=0;mobs[9].hp=23;mobs[10].maxHp=0;
    mobs[11].z=10;mobs[12].x=-100;mobs[13].mob=false;
    mobs[14].z=NAN;mobs[15].x=INFINITY;mobs[16].z=0;
    assert(!step(0) && barTracking && !p.level.scans);
    assert(step(1)==2 && bars.shown(1) && bars.shown(2));
    for(int i=3;i<=17;++i)assert(!bars.shown(i));
    auto first=ui.life[0].left>ui.life[1].left?ui.life[0]:ui.life[1];
    assert(first.left==305 && first.right==323);
    mobs[0].hp=1;mobs[0].x=.5f;
    assert(step(17)==2 && !p.region.probes && p.level.scans==1);
    auto moved=ui.life[0].left>ui.life[1].left?ui.life[0]:ui.life[1];
    assert(moved.left>first.left && moved.right-moved.left==1.5f);
    p.level.byId.erase(1);
    assert(step(22)==1 && !bars.shown(1));
    p.region.wall=true;
    assert(!step(108) && !bars.shown(2));
    p.region.wall=false;
    assert(step(210)==1 && bars.shown(2));
    assert(step(420,false)==1 && bars.shown(2));
    assert(step(423)==1);
    ++world;assert(!step(431) && !bars.shown(2));
    ray.dim=1;assert(!step(455));assert(step(462)==1 && bars.shown(8));
    bars.reset();assert(!barTracking && !bars.shown(8));
    std::cout<<"PASS: unselected mobs, health changes, filtering, walls, player camera, dimension, removal, fallback and 32 toggle cases\n";
    ray.dim=0;p.level.byId.clear();mobs.assign(240,Actor{});
    for(size_t i=0;i<mobs.size();++i){
        auto& a=mobs[i];a.id=100+i;a.x=(int(i%20)-10)*.8f;a.z=-10.f-float(i/20);
        p.level.byId[a.id]=&a;
    }
    assert(!step(500));
    auto scans=p.level.scans;
    for(int j=0;j<24;++j)assert(step(510+j*16)==size_t(10*(j+1)));
    assert(p.level.scans-scans<=4);
    for(int j=0;j<120;++j)assert(step(910+j*16)==240);
    p.region.wall=true;
    for(int j=0;j<24;++j)step(2900+j*16);
    assert(ui.life.empty());
    std::cout<<"PASS: 240 mobs, bounded probes, 120 steady frames, one fill batch, no starvation or permanent stale bars\n";
}
