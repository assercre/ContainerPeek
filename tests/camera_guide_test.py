"""Exercise the world selection and cursor routing with a mock render pass."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

guide = (build.ROOT/'src/CameraGuide.h').read_text(encoding='utf8')
ink = (build.ROOT/'src/WhiteOutline.h').read_text(encoding='utf8')
test = r"""
#include "CameraRay.h"
#include <cassert>
#include <atomic>
#include <mutex>
#include <iostream>
#include <set>
struct Vec3 {float x,y,z;};
namespace mce {struct Color{float r,g,b,a;};}
struct ShaderColor{mce::Color color;bool dirty;};
struct CaptureLines{
    std::vector<std::array<float,3>> vertices;
    void vertex(float x,float y,float z){vertices.push_back({x,y,z});}
};
struct BlockPos { int x,y,z; };
struct BlockSource {
    bool loaded=true, air=false, paired=false;
    std::string_view name="minecraft:stone";
    std::string_view getTypeName()const{return name;}
    bool getChunkAt(BlockPos){return loaded;}
    BlockSource& getBlock(BlockPos){return *this;}
    bool isAir()const{return air;}
};
struct Player {
    BlockSource region;
    bool isAlive(){return true;}
    bool isInWorld(){return true;}
    BlockSource& getDimensionBlockSource(){return region;}
};
struct IClientInstance {
    Player p;
    bool game=true;
    Player* getLocalPlayer(){return &p;}
    bool isInGameInputEnabled(){return game;}
};
struct BaseActorRenderContext {
    IClientInstance& mClientInstance;
    bool mImpl=true, mIsRenderingOnMap=false;
};
struct MinecraftUIRenderContext {};
struct UIControl {};
namespace peek::camera {
#define LL_TYPE_INSTANCE_HOOK(name,prio,cls,func,ret,...) ret name(__VA_ARGS__)
std::atomic<IClientInstance const*> guideOwner=nullptr;
struct Frame {
    IClientInstance* owner=nullptr;
    int when=1;
    std::optional<Sight> selected;
    std::optional<Pose> pose=Pose{0,{0,0,0},{0,0,1}};
} frame;
std::mutex frameMutex;
Frame current(IClientInstance&,Player&){return frame;}
std::optional<Target> hit;
double configuredDistance=cameraReach;
Sight pick(Player&,Pose pose,double range){
    assert(range==configuredDistance);
    return sightLine(0,hit,pose.eye,pose.forward,range);
}
Sight worldPick(Player& p,Pose pose,int){return pick(p,pose,configuredDistance);}
auto aimAt(BlockSource&,Sight const& ray){return resolveSight(ray,[](Target){return std::optional<Target>{};});}
int cursorCount=0, effects=0;
std::vector<int> drawn;
""" + ink[ink.index("template<class Sink>"):ink.index("inline bool whiteOutline(")] + r"""
bool haveMaterial=true;
std::optional<Target> chestMate(BlockSource& r,Target at){
    if(!r.paired)return {};
    ++at.x;return at;
}
Layout submitted{};
bool whiteOutline(BaseActorRenderContext&,BlockSource&,BlockPos const& p,BlockSource const&,Layout const& l){
    submitted=l;
    if(!haveMaterial)return false;
    drawn.push_back(p.x);
    return true;
}
bool markedBed(IClientInstance const&,BlockPos const&){return false;}
bool heartCovered=false;
bool markedHeart(IClientInstance const&,BlockSource&,BlockPos const&){return heartCovered;}
void villageLine(BaseActorRenderContext&,IClientInstance&){}
void origin(BaseActorRenderContext&){++effects;}
void origin(BaseActorRenderContext&,BlockSource&,BlockPos const& pos,bool){drawn.push_back(pos.x);}
void origin(MinecraftUIRenderContext&,IClientInstance&,UIControl&,int){++cursorCount;}
void renderHitSelect(BaseActorRenderContext&,BlockSource&,BlockPos const&,bool);
""" + guide[guide.index("inline std::atomic_bool outlined"):guide.index("inline bool cursor(")] + r"""
void renderHitSelect(BaseActorRenderContext& c,BlockSource& s,BlockPos const& p,bool f){BodySelection(c,s,p,f);}
}
int main(){
    using namespace peek;
    using namespace peek::camera;
    for(float height:{1.f,.95f,.4375f,.3125f}){
        CaptureLines batch;
        edges({-1.5f,.01f,-2.f},{-.5f,.01f+height,-1.f},batch);
        assert(batch.vertices.size()==24);
        std::set<std::pair<std::array<float,3>,std::array<float,3>>> unique;
        for(size_t i=0;i<24;i+=2){
            auto a=batch.vertices[i],b=batch.vertices[i+1];
            assert((a[0]!=b[0])+(a[1]!=b[1])+(a[2]!=b[2])==1);
            assert(a<b);unique.emplace(a,b);
        }
        assert(unique.size()==12);
    }
    for(int width=1;width<=4;++width)for(float dist:{.5f,3.f,15.f,42.f})for(float pixels:{360.f,720.f,1440.f}){
        ScreenStroke s{{1,0,0},{0,1,0},{0,0,-1},2.f/pixels,width};
        CaptureLines batch;
        s.emit({-.5f,-.25f,-dist-1.f},{.5f,.2f,-dist},batch);
        assert(int(batch.vertices.size())==24*width);
        for(size_t i=0;i<batch.vertices.size();i+=2*width){
            for(int j=1;j<width;j++){
                // Test actual separation after projection at each endpoint.
                for(int end:{0,1}){
                    auto a=batch.vertices[i+2*j+end-2],b=batch.vertices[i+2*j+end];
                    float delta=std::hypot(a[0]-b[0],a[1]-b[1])*pixels/(-2.f*b[2]);
                    assert(std::abs(delta-1.f)<.001f && b[2]==a[2]);
                }
            }
        }
    }
    CaptureLines fallback;
    ScreenStroke{{1,0,0},{0,1,0},{0,0,-1},0.f,4}.emit({0,0,0},{1,1,1},fallback);
    assert(fallback.vertices.size()==24);
    ShaderColor shader{{0,.25f,.5f,.75f},false};
    {
        WhiteInk ink(shader);
        auto c=shader.color;
        assert(c.r==1 && c.g==1 && c.b==1 && c.a==1 && shader.dirty);
        shader.dirty=false;
    }
    assert(shader.dirty && shader.color.r==0 && shader.color.g==.25f && shader.color.b==.5f && shader.color.a==.75f);
    {
        WhiteInk blue(shader,0x1789d9,.33f);
        auto c=shader.color;
        assert(c.r==23.f/255 && c.g==137.f/255 && c.b==217.f/255 && c.a==.33f);
    }
    assert(shader.color.r==0 && shader.color.g==.25f && shader.color.b==.5f && shader.color.a==.75f);
    IClientInstance client,other;
    BaseActorRenderContext ctx{client};
    MinecraftUIRenderContext ui;
    UIControl control;
    auto body=[&](){BodySelection(ctx,client.p.region,{-9,0,0},false);BodyCursor(ui,client,control,0);};
    body();assert(cursorCount==1 && drawn.back()==-9);
    guideLayout.focus.aim=true;
    guideOwner=&client;frame.owner=&client;
    body();assert(cursorCount==1 && drawn.size()==1);
    BodyCursor(ui,other,control,0);assert(cursorCount==2);
    configuredDistance=42;
    hit=Target{0,7,6,2};
    WorldSelection(ctx);WorldSelection(ctx);
    assert(effects==2 && drawn.size()==2 && drawn.back()==7 && !submitting && outlined);
    assert(frame.selected && frame.selected->direct==hit && frame.selected->limit==42);
    configuredDistance=cameraReach;
    frame.selected.reset();hit.reset();WorldSelection(ctx);
    assert(frame.selected && !frame.selected->direct);
    frame.selected.reset();hit=forEntity(0,233);WorldSelection(ctx);
    frame.selected.reset();hit=Target{0,11,4,9};client.p.region.loaded=false;WorldSelection(ctx);
    frame.selected.reset();client.p.region.loaded=true;client.p.region.air=true;WorldSelection(ctx);
    frame.selected.reset();client.p.region.air=false;client.game=false;WorldSelection(ctx);
    assert(drawn.size()==2);
    haveMaterial=false;client.game=true;outlined=false;
    WorldSelection(ctx);assert(!outlined && !submitting && drawn.size()==3 && drawn.back()==11);
    std::cout<<"PASS: white lines, 12 unique edges, partial heights, shader restoration and vanilla fallback\n";
    Layout settings;
    settings.outlineColor=0x2377ee;settings.outlineWidth=3;settings.outlineAlpha=.67f;
    settings.outlineOnlyKnown=true;
    auto& region=client.p.region;
    auto render=[&](bool drawnNow){
        auto n=drawn.size();frame.selected.reset();outlined=false;
        WorldSelection(ctx);
        assert(drawn.size()==n+size_t(drawnNow));
        assert(frame.selected && frame.selected->direct==hit);
    };
    // Disabled styles must not fall through to the native outline, and
    // should not erase the hit that drives the HUD.
    configureGuide(settings);render(false);
    haveMaterial=true;
    region.name="minecraft:chest";render(false);
    settings.focus.aim=true;configureGuide(settings);render(true);
    assert(submitted.outlineColor==0x2377ee && submitted.outlineWidth==3 &&
           submitted.outlineAlpha==.67f && outlined);
    settings.filters.disabled.set(types::lookup("chest"));configureGuide(settings);render(false);
    region.paired=true;render(true);
    settings.filters.disabled.set(types::lookup("double_chest"));configureGuide(settings);render(false);
    settings.outlineOnlyKnown=false;configureGuide(settings);render(true);
    settings.outlineEnabled=false;configureGuide(settings);render(false);
    settings.outlineEnabled=true;settings.outlineAlpha=0;configureGuide(settings);render(false);
    settings.outlineAlpha=1;configureGuide(settings);render(true);
    std::cout<<"PASS: 48 width/distance/resolution combinations, tint, opacity, category and paired filters\n";
    region.name="minecraft:creaking_heart";heartCovered=true;render(false);
    heartCovered=false;render(true);
    guideOwner=nullptr;heartCovered=true;
    auto before=drawn.size();BodySelection(ctx,region,{-9,0,0},true);assert(drawn.size()==before);
    heartCovered=false;body();assert(cursorCount==3 && drawn.back()==-9);
    hideSelection=true;
    before=drawn.size();region.name="minecraft:wheat";body();assert(drawn.size()==before);
    region.name="minecraft:stone";body();assert(drawn.size()==before+1);
    hideSelection=false;region.name="minecraft:wheat";body();assert(drawn.size()==before+2);
    std::cout<<"PASS: camera-only selection, deduplication, air, entities, unload, pause, native cursor and body restoration\n";
}
"""
(build.BUILD/'guide-fixture.cpp').write_text(test, encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8',
          '/I'+str(build.ROOT/'src'),'guide-fixture.cpp','/Fe:guide-fixture.exe')
build.run(build.BUILD/'guide-fixture.exe')
