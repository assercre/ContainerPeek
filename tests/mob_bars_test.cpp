// Exercise the live overlay against an in-memory level and a fill recorder.
// No selected entity, server connection, world file, or running game required.
#include "../src/CameraRay.h"
#include <cassert>
#include <functional>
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
enum class ActorType {Mob};
enum class ShapeType {CollisionForCamera};
enum class HitResultType {Miss,Tile};
struct HitResult {HitResultType mType;};
struct Actor {
    uint64_t id=1; float x=0,z=-10;
    int hp=12,maxHp=20,dim=0;
    bool mRemoved=false,invisible=false,dead=false,player=false,mob=true;
    std::string type="minecraft:cow",name;
    bool hasRuntimeID()const{return id>0;}
    bool isInWorld()const{return !mRemoved;}
    bool isPlayer()const{return player;}
    bool hasType(ActorType)const{return mob;}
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
struct Level {
    int scans=0,lookups=0;
    std::unordered_map<uint64_t,Actor*> byId;
    std::vector<Actor*> getRuntimeActorList(){
        ++scans;std::vector<Actor*> list{nullptr};
        for(auto const& v:byId)list.push_back(v.second);
        if(!byId.empty())list.push_back(byId.begin()->second);
        return list;
    }
    Actor* getRuntimeEntity(ActorRuntimeID id,bool){
        ++lookups;
        auto it=byId.find(id.rawID);
        return it==byId.end()?nullptr:it->second;
    }
};
struct Block {};
struct BlockSource {
    bool wall=false;
    float blockedX=1000.f,blockedAbove=1000.f;
    int probes=0;
    using BlockTest=std::function<bool(BlockSource const&,Block const&,bool)>;
    HitResult clip(Vec3,Vec3 head,bool,ShapeType shape,int,bool,bool,Actor*,BlockTest const& check,bool){
        ++probes;
        assert(shape==ShapeType::CollisionForCamera);
        if(!wall && head.x!=blockedX && head.y<blockedAbove)return {HitResultType::Miss};
        // Match the SDK. A default-constructed callback formerly passed all
        // tests because the fake clip accepted nullptr and never called it.
        assert(check && check(*this,Block{},false) && check(*this,Block{},true));
        return {HitResultType::Tile};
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
namespace ui {enum class TextAlignment{Center};}
struct TextMeasureData {float size,extra;bool shadow,b,c;ui::TextAlignment alignment;};
struct CaretMeasureData {int at;bool visible;};
struct MinecraftUIRenderContext{
    IClientInstance mClient;
    std::vector<RectangleArea> life;
    int flushes=0;
    int textBatches=0,trail=0;
    unsigned tint=0;
    float opacity=0,height=320.f;
    std::vector<std::string> labels;
    void drawDebugText(RectangleArea r,std::string value,mce::Color,float alpha,ui::TextAlignment,
                       TextMeasureData style,CaretMeasureData){
        assert(style.size>0 && r.top>=0 && r.left>=0 && r.right<=640 && alpha==opacity);
        labels.emplace_back(value);
    }
    void flushText(float,std::nullopt_t){++textBatches;}
    void fillRectangle(RectangleArea r,mce::Color c,float alpha){
        assert(r.left>=0 && r.right<=640 && r.left<r.right);
        assert(r.top>=0 && r.bottom<=height && r.top<r.bottom);
        if(c.rgb==0xffdf9a)++trail;
        for(auto color:extra::Tools::barColors)if(c.rgb==color){life.push_back(r);tint=color;opacity=alpha;}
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
    extra::Tools tools;
    auto language=loc::Lang::Chinese;
    float pixel=.25f;
    MobBars::Cards cards{};
    auto step=[&](int ms,bool fresh=true){
        auto now=t+std::chrono::milliseconds(ms);
        if(fresh)frame.when=now;
        ui.life.clear();ui.flushes=0;p.region.probes=0;p.level.lookups=0;
        ui.labels.clear();ui.textBatches=0;ui.trail=0;
        bars.draw(ui,p,ray,640,ui.height,pixel,now,world,tools,language,cards);
        assert(ui.textBatches==int(!ui.labels.empty()));
        assert(p.region.probes<=10 && ui.flushes==int(!ui.life.empty()));
        return ui.life.size();
    };
    assert(tools.overheadHealth && tools.barMode==1 && !tools.barInjuredOnly);
    assert(tools.barTint==5 && tools.barScale==60 && tools.barLimit==48);
    tools=extra::Tools::storageDefaults();
    for(bool active:{false,true})for(bool priority:{false,true})for(bool lamium:{false,true})
    for(bool allowed:{false,true})for(bool shown:{false,true})for(bool injuredOnly:{true,false}){
        tools.overheadHealth=active;tools.preferPreviewHealth=priority;
        tools.barInjuredOnly=injuredOnly;
        for(int mode=0;mode<3;++mode){
            tools.barMode=mode;
            bool preview=!lamium || priority;
            if(active)preview=mode?mode==2:preview && !shown;
            assert(tools.previewHealth(allowed,lamium,shown)==(allowed && preview));
        }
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
    auto first=ui.life[0].left<ui.life[1].left?ui.life[0]:ui.life[1];
    assert(first.left==305 && first.right==323);
    mobs[0].hp=1;mobs[0].x=.5f;
    assert(step(17)==2 && !p.region.probes && p.level.scans==1);
    auto moved=ui.life[0].left<ui.life[1].left?ui.life[0]:ui.life[1];
    assert(moved.left<first.left && moved.right-moved.left==1.5f);
    p.level.byId.erase(1);
    assert(step(22)==1 && !bars.shown(1));
    p.region.wall=true;
    assert(!step(108) && !bars.shown(2));
    p.region.wall=false;
    assert(step(210)==1 && bars.shown(2));
    assert(step(420,false)==0 && !bars.shown(2));
    assert(step(423)==1);
    ++world;assert(!step(431) && !bars.shown(2));
    ray.dim=1;assert(!step(455));assert(step(462)==1 && bars.shown(8));
    bars.reset();assert(!barTracking && !bars.shown(8));
    std::cout<<"PASS: unselected mobs, health changes, filtering, walls, stale camera, dimension, removal, fallback and 192 display combinations\n";
    ray.dim=0;p.level.byId.clear();mobs.assign(240,Actor{});
    for(size_t i=0;i<mobs.size();++i){
        auto& a=mobs[i];a.id=100+i;a.x=(int(i%20)-10)*.8f;a.z=-10.f-float(i/20);
        p.level.byId[a.id]=&a;
    }
    tools.barLimit=128;tools.barAvoid=false;
    assert(!step(500));
    auto scans=p.level.scans;
    for(int j=0;j<24;++j)assert(step(510+j*16)==size_t(std::min(128,10*(j+1))));
    assert(p.level.scans-scans<=4);
    for(int j=0;j<120;++j)assert(step(910+j*16)==128 && p.level.lookups<=128);
    p.region.wall=true;
    for(int j=0;j<24;++j)step(2900+j*16);
    assert(ui.life.empty());
    std::cout<<"PASS: 240 mobs, bounded probes, 120 steady frames, one fill batch, 128 nearest bars, no stale bars\n";
    p.region.wall=false;
    p.level.byId.clear();mobs.assign(500,Actor{});
    for(size_t i=0;i<mobs.size();++i){
        auto& a=mobs[i];a.id=100+i;a.z=-10.f-i*.02f;p.level.byId[a.id]=&a;
    }
    tools.barRange=8;assert(!step(4000) && !p.level.lookups && !p.region.probes);
    tools.barRange=16;tools.barLimit=4;tools.barAvoid=false;
    assert(step(4020)==4 && p.level.lookups==4 && p.region.probes==4);
    for(unsigned i=100;i<104;++i)assert(bars.shown(i));
    assert(!bars.shown(104));
    tools.barAvoid=true;
    assert(step(4050)==1 && bars.shown(100) && !bars.shown(101));
    ray.direct=forEntity(0,105);
    assert(step(4060)==1 && bars.shown(105) && !bars.shown(100));
    assert(p.level.lookups<100);
    tools.barScale=50;assert(step(4070)>=1 && bars.shown(105));
    auto small=ui.life.front();tools.barScale=200;assert(step(4080)==1);
    auto big=ui.life.front();
    assert(big.right-big.left==4*(small.right-small.left));
    tools.barAvoid=false;tools.barLimit=32;
    for(int j=0;j<12;++j)step(4100+j*16);
    assert(ui.life.size()==32 && p.level.lookups==32 && bars.shown(105));
    std::cout<<"PASS: 500 mob range, limit, overlap priority, target override, scale and bounded runtime lookups\n";
    ++world;ray.direct.reset();tools.barAvoid=true;tools.barScale=100;
    p.level.byId.clear();mobs[0].x=0;mobs[1].x=.5f;
    p.level.byId[100]=&mobs[0];p.level.byId[101]=&mobs[1];
    p.region.blockedX=0;
    assert(!step(5000));step(5010);
    for(int i=1;i<=32;++i)assert(step(5010+16*i)==1 && bars.shown(101) && !bars.shown(100));
    p.region.blockedX=1000;
    assert(step(5700)==1 && bars.shown(100));
    std::cout<<"PASS: blocked overlapping mob cannot evict a visible neighbour during retries\n";
    tools.barInjuredOnly=true;
    ray.direct=forEntity(0,100);
    mobs[0].hp=mobs[0].maxHp;
    assert(step(5710)==1 && !bars.shown(100) && bars.shown(101));
    mobs[1].hp=mobs[1].maxHp;
    assert(!step(5720) && !bars.shown(101) && !p.region.probes);
    mobs[0].hp-=1;
    assert(step(5730)==1 && bars.shown(100));
    mobs[0].hp+=1;
    assert(!step(5740) && !bars.shown(100));
    tools.barInjuredOnly=false;
    assert(step(5750)==1 && bars.shown(100));
    tools.barInjuredOnly=true;tools.barAvoid=false;tools.barLimit=4;
    ray.direct.reset();p.level.byId.clear();
    for(int i=0;i<12;++i){
        mobs[i].maxHp=40;
        mobs[i].hp=i<8?40:39;
        p.level.byId[mobs[i].id]=&mobs[i];
    }
    assert(step(6000)==4 && p.region.probes==4);
    for(int i=0;i<12;++i)assert(bars.shown(mobs[i].id)==(i>=8));
    std::cout<<"PASS: injured-only toggle, immediate heal/damage, full-health focus, overlap, bar limit and ray budget\n";
    using T=extra::Tools;
    tools=T::storageDefaults();
    p.level.byId.clear();mobs.assign(4,Actor{});
    std::string_view types[]={"zombie","cow","villager_v2","wither"};
    for(int i=0;i<4;++i){
        auto& a=mobs[i];a.id=i+200;a.x=(i-2)*4.f;a.type=types[i];
        p.level.byId[a.id]=&a;
    }
    for(int i=0;i<4;++i){
        tools.barGroups=1<<i;
        assert(step(6400+5*i)==1 && bars.shown(200+i) && ui.labels.empty());
    }
    auto regular=ui.life.front();
    tools.barFeatures=T::LargeSpecial;
    assert(step(6425)==1 && ui.life.front().right-ui.life.front().left>regular.right-regular.left);
    // In a window with GUI scale 1 and a 110% bar, toggling special
    // enlargement used to leave both versions at 64 physical pixels.
    ui.height=726.f;pixel=1.f;tools.barScale=110;
    tools.barFeatures=0;
    assert(step(6426)==1);regular=ui.life.front();
    tools.barFeatures=T::LargeSpecial;
    assert(step(6427)==1 && ui.life.front().right-ui.life.front().left >
           1.4f*(regular.right-regular.left));
    ui.height=320.f;pixel=.25f;tools.barScale=100;
    tools.barGroups=0;assert(!step(6430) && !p.level.lookups && !p.region.probes);
    tools.barGroups=T::Other;
    tools.barFeatures=T::Numbers|T::Species|T::Damage;
    tools.barOpacity=45;tools.barTint=5;
    assert(step(6440)==1 && ui.labels.front()=="牛 12/20" && ui.tint==T::barColors[1]);
    assert(std::abs(ui.opacity-.45f)<.001f && !ui.trail);
    language=loc::Lang::English;mobs[1].hp=9;
    assert(step(6450)==1 && ui.labels.front()=="Cow 9/20" && ui.tint==T::barColors[4] && ui.trail==1);
    mobs[1].hp=1;
    assert(step(6460)==1 && ui.tint==T::barColors[0] && ui.trail==1);
    assert(step(6880)==1 && !ui.trail);
    tools.barGroups=15;
    tools.barFeatures=T::Numbers;
    tools.barAvoid=false;
    assert(step(6890)==4 && ui.labels.size()==4 && ui.labels.front()=="12/20");
    std::cout<<"PASS: all four groups, special size, adaptive colours, opacity, cached names, values, hurt trail, one text batch\n";
    ++world;tools=T{};p.level.byId.clear();mobs.assign(2,Actor{});
    mobs[0].id=400;mobs[1].id=401;mobs[1].x=1.25f;
    for(auto& a:mobs)p.level.byId[a.id]=&a;
    p.region.blockedAbove=1.55f;
    assert(!step(6900));
    assert(step(6901)==2 && ui.labels.size()==2 && p.region.probes==4);
    assert(step(7002)==2 && p.region.probes==2);
    p.region.wall=true;assert(!step(7103) && p.region.probes==4);
    p.region.wall=false;p.region.blockedAbove=1000.f;
    ++world;tools.barFeatures=0;tools.barScale=100;mobs[1].x=1.9f;
    assert(!step(7110));assert(step(7111)==2);
    assert(ui.life.front().left-ui.life.back().left>=32.f);
    mobs[1].x=.1f;assert(step(7112)==1);
    ++world;tools=T{};p.level.byId.erase(401);mobs[0].z=-2;frame.eye[1]=.05;
    assert(!step(7120));assert(step(7121)==1 && ui.labels.size()==1 && ui.life.front().top<12);
    cards.roster={280,350,0,12};assert(!step(7121));
    cards={};cards.info={295,360,0,12};assert(!step(7121));
    cards={};cards.diagnostics={290,360,0,12};assert(!step(7121));
    for(auto* field:{&cards.survey,&cards.hsa,&cards.lockTitle}){
        cards={};*field={290,360,0,12};
        assert(!step(7121) && ui.labels.empty() && !p.region.probes && !p.level.lookups);
        tools.barAvoid=false;assert(step(7121)==1 && ui.labels.size()==1);
        tools.barAvoid=true;
        *field={290,360,0,2}; // Panel only grazes the caption, not the health fill.
        assert(!step(7121) && ui.labels.empty());
        *field={5,245,0,120};assert(step(7121)==1);
        *field={};assert(step(7121)==1 && ui.labels.size()==1);
    }
    std::cout<<"PASS: live survey, HSA and lock title reservations, caption clipping, no repeat probes, immediate release\n";
    cards.diagnostics={290,360,0,12};
    tools.barAvoid=false;assert(step(7121)==1);tools.barAvoid=true;
    cards={};assert(step(7121)==1);
    frame.eye[1]=-.25;assert(!step(7122));frame.eye=ray.eye;
    tools.barAvoid=false;
    std::cout<<"PASS: partial cover, full walls, slight overlap correction, upper edge, offscreen filtering\n";
    p.level.byId.clear();mobs.assign(300,Actor{});
    for(int i=0;i<300;++i){
        auto& a=mobs[i];a.id=500+i;a.hp=20;p.level.byId[a.id]=&a;
    }
    tools.barInjuredOnly=true;
    ++world;assert(!step(7199));
    assert(!step(7200) && !p.region.probes);
    assert(!step(7205) && !p.level.lookups);
    mobs.back().hp=18;
    ray.direct=forEntity(0,mobs.back().id);
    assert(step(7210)==1 && p.level.lookups==1 && bars.shown(mobs.back().id));
    mobs.front().hp=5;ray.direct.reset();
    assert(step(7250)==2 && bars.shown(mobs.front().id));
    std::cout<<"PASS: dense healthy crowd skips repeat lookups, focus sample remains live, 50 ms refresh\n";
    // 2560x1440, four physical pixels per GUI point. The second villager's
    // 160 px bar straddles a right-hand preview starting at physical x=1792.
    ++world;tools=T{};tools.barScale=110;ui.height=360;pixel=.25f;
    p.level.byId.clear();mobs.assign(2,Actor{});
    for(int i=0;i<2;++i){
        auto& a=mobs[i];a.id=810+i;a.type="villager_v2";a.hp=20;a.z=-8;
        p.level.byId[a.id]=&a;
    }
    mobs[1].x=-117.25f*8.f/180.f;
    ray.direct=forEntity(0,810);
    assert(!step(7300));assert(step(7301)==2 && ui.labels.back()=="20/20");
    auto bar=ui.life.back();
    assert(bar.left*4-5==1669 && bar.right*4+5==1829);
    cards.preview={1792.f/4,637,120,354};
    tools.barMode=0;
    for(int i=0;i<60;++i){
        assert(step(7302+i)==1 && ui.labels.size()==1 && ui.labels.front()=="20/20");
        assert(bars.shown(810) && !bars.shown(811) && !tools.previewHealth(true,false,bars.shown(810)));
        assert(p.level.lookups==1 && !p.region.probes);
    }
    cards.preview[3]=bar.top-2; // Only the number touches the card.
    assert(step(7362)==1 && !bars.shown(811) && ui.labels.size()==1);
    tools.barAvoid=false;assert(step(7363)==2 && ui.labels.size()==2);
    tools.barAvoid=true;cards.preview={458,637,120,354};
    assert(step(7364)==2 && bars.shown(811));
    cards.preview={448,637,120,354};assert(step(7365)==1);
    cards.preview={};assert(step(7366)==2 && bars.shown(811) && ui.labels.size()==2);
    std::cout<<"PASS: fullscreen preview hides intersecting health and number together, no focus flicker, release and opt-out\n";
}
