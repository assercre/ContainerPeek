"""Run the actual village draw path against a HUD recorder and four rotated beds."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
bounds=(build.ROOT/'src/VillageBounds.h').read_text('utf8')
claim=(build.ROOT/'src/ReadVillage.h').read_text('utf8')
camera=(build.ROOT/'src/FreeCamera.h').read_text('utf8')
hud_fixture=r"""
#include "CameraRay.h"
#include <atomic>
#include <cassert>
#include <iostream>
#include <mutex>
#include <map>
#include <set>
#include <tuple>
using namespace peek;
struct Vec3 {float x{},y{},z{};Vec3 const& get()const{return *this;}};
#include "VillageStroke.h"
struct BlockPos {int x,y,z;auto operator<=>(BlockPos const&)const=default;};
struct AABB {Vec3 min,max;};
struct BlockSource;
struct Block {
    std::string name="minecraft:air";int head=-1;BlockPos other{};
    auto const& getTypeName()const{return name;}
    auto const& getBlockType()const{return *this;}
    bool getSecondPart(BlockSource&,BlockPos,BlockPos& p)const{p=other;return head>=0;}
    AABB getOutline(Block const&,BlockSource&,BlockPos p,AABB&)const{
        auto otherPos=(head==1 && other.x!=p.x)?other:p;
        return {{float(std::min(p.x,otherPos.x)),float(p.y),float(std::min(p.z,otherPos.z))},
                {std::max(p.x,otherPos.x)+1.f,p.y+(head<0?1.f:.5625f),std::max(p.z,otherPos.z)+1.f}};
    }
};
struct BlockSource{
    std::map<BlockPos,Block> blocks;
    mutable int reads=0,chunks=0;
    int dim=0;
    int getDimensionId()const{return dim;}
    bool getChunkAt(BlockPos pos)const{++chunks;return blocks.count(pos);}
    Block const& getBlock(BlockPos p)const{++reads;return blocks.at(p);}
};
namespace peek {
auto blockStates(Block const& b){return &b;}
int tagNumber(Block const& b,std::string_view k,int){assert(k=="head_piece_bit");return b.head;}
namespace village {
""" + claim[claim.index("inline std::optional<BlockPos> otherHalf("):claim.index("// Owner tick only.")] + r"""
}}
struct ActorRuntimeID{uint64_t rawID;};
struct Actor {
    bool alive=true;int dim=0;uint64_t runtime=109;
    bool hidden=false;
    bool isInvisible()const{return hidden;}
    bool isInWorld()const{return true;}bool isAlive()const{return alive;}
    int getDimensionId()const{return dim;}
    std::string type="minecraft:villager_v2";
    std::string getTypeName()const{return type;}
    ActorRuntimeID getRuntimeID()const{return {runtime};}
    Vec3 getPosition()const{return {3,0,-8};}
    Vec3 getInterpolatedPosition(float)const{return getPosition();}
    AABB getAABB()const{return {{2.7f,0,-8.3f},{3.3f,1.95f,-7.7f}};}
};
struct Player:Actor{
    Actor a;BlockSource region;
    auto& getLevel(){return *this;}
    auto& getDimensionBlockSource(){return region;}
    Actor* getRuntimeEntity(ActorRuntimeID id,bool){return id.rawID==a.runtime?&a:nullptr;}
};
struct IClientInstance{Player p; Player* getLocalPlayer(){return &p;}};
struct RectangleArea {float x0,x1,y0,y1;bool operator==(RectangleArea const&)const=default;};
struct HashedString{std::string text;};
namespace mce {
struct Color{
    unsigned tint=0;float r=0,g=0,b=0;
    Color(unsigned c):tint(c),r(((c>>16)&255)/255.f),g(((c>>8)&255)/255.f),b((c&255)/255.f){}
    Color(float,float,float,float){}
};
enum class PrimitiveMode {QuadList};
struct RenderMaterialGroup {static int common(){return 0;}};
struct MaterialPtr {
    static inline bool available=false,solidAvailable=false;
    bool flat=false,mRenderMaterialInfoPtr=false;
    MaterialPtr(int,HashedString s):flat(s.text=="ui_fill_color"){
        assert(flat || s.text=="ui_fill_gradient");
        mRenderMaterialInfoPtr=flat?solidAvailable:available;
    }
};
}
#define PEEK_VILLAGE_BATCH_TEST
struct Tessellator {
    struct Vertex{float x,y,opacity;unsigned color;bool operator==(Vertex const&)const=default;};
    std::vector<Vertex> data;
    unsigned tint{},capacity{};float alpha{};
    int mBufferResourceService{};
    Tessellator(int=0){}
    void begin(int,mce::PrimitiveMode,int n,bool){capacity=n;}
    void color(float r,float g,float b,float a){
        tint=(unsigned(std::round(r*255))<<16)|(unsigned(std::round(g*255))<<8)|unsigned(std::round(b*255));
        alpha=a;
    }
    void vertex(float x,float y,float z){
        assert(data.size()<capacity && z==0 && std::isfinite(x+y) && alpha>=0 && alpha<=1);
        data.push_back({x,y,alpha,tint});
    }
};
struct Projection {
    struct Matrix{float values[4][4]{};float (*_m)[4][4]=&values;};
    Matrix matrix;Projection* stack=this;
    bool enabled=true;
    Projection(){matrix.values[3][3]=1;}
    bool empty(){return !enabled;}
    Matrix& top(){return matrix;}
};
struct ScreenContext{
    Tessellator tessellator;
    Projection projection;
    struct {Projection* projectionMatrixStack;} camera{&projection};
    int currentShaderColor=0;
    unsigned batches=0;
    std::vector<Tessellator::Vertex> data;
};
struct WhiteInk {
    static inline unsigned tint;
    static inline float opacity;
    int& state;
    explicit WhiteInk(int& i,unsigned c=0xffffff,float a=1.f):state(i){
        assert(!i);i=1;tint=c;opacity=a;
    }
    ~WhiteInk(){state=0;}
};
struct OffscreenCaptureDescription{};
namespace MeshHelpers {
    void renderMeshImmediately(ScreenContext& s,Tessellator& t,mce::MaterialPtr& mat,OffscreenCaptureDescription){
        assert(!t.data.empty() && t.data.size()%4==0 && s.currentShaderColor==1);
        assert(mat.mRenderMaterialInfoPtr);
        ++s.batches;
        if(mat.flat){
            for(auto v:t.data){
                assert(v.color==0 && v.opacity==0);
                v.color=WhiteInk::tint;v.opacity=WhiteInk::opacity;
                s.data.push_back(v);
            }
            t.data.clear();
            return;
        }
        s.data=std::move(t.data);
    }
}
std::map<unsigned,std::vector<RectangleArea>> draws;
std::vector<RectangleArea> fringe;
struct MinecraftUIRenderContext {
    IClientInstance& mClient;
    float w=960,h=540;
    unsigned flushes=0;
    ScreenContext mScreenContext;
    void fillRectangle(RectangleArea b,mce::Color c,float a){
        assert(a>0.f && a<=1.f && b.x0>=0 && b.x0<b.x1 && b.x1<=w && b.y0>=0 && b.y0<b.y1 && b.y1<=h);
        if(a<1.f){fringe.push_back(b);return;}
        draws[c.tint].push_back(b);
    }
    void flushImages(mce::Color,float,HashedString name){
        ++flushes;assert(name.text=="ui_fillColor");
    }
};
namespace peek::camera{
Vec3 vector3(Point p){return {float(p[0]),float(p[1]),float(p[2])};}
""" + camera[camera.index("struct Rendered {"):camera.index("inline std::mutex frameMutex")] + r"""
}
#include "VillageLine.h"
namespace peek::camera{
inline std::mutex frameMutex;
inline Rendered frame;
inline std::atomic_bool heartTracking=false;
}
"""
code=hud_fixture+r"""
#include "CreakingLink.h"
#define PEEK_SIGNALS_TEST
#include "RouteMarks.h"
#include "VillagePins.h"
using Level=Player;
namespace peek::village {
struct Watch {
    static ResidentKey identity(Actor* a,int dim){
        return a && a->isAlive() && a->dim==dim?ResidentKey{a->runtime,301}:ResidentKey{};
    }
};
}
""" + bounds[bounds.index("namespace peek::camera {"):] + r"""
int main(){
    using namespace peek::camera;
    Layout style;IClientInstance client;MinecraftUIRenderContext ui{client};
    auto& region=client.p.region;
    BlockPos head{0,0,-7},job{-3,0,-5};
    Target pillow{0,head.x,0,head.z},station{0,job.x,0,job.z},actor=forEntity(0,109);
    auto ray=sightLine(0,actor,{0,1.7,0},{0,0,-1},6.);
    Rendered shot{};
    {
        auto& list=village::pinned;
        list.clear();list.count=1;
        auto& row=list.rows[0];row.key={109,301};row.loaded=true;row.rank=2;
        row.area={{23,-10,-5,-27,village::minimumMark},{23,10,9,-7,village::maximumMark},1};
        Layout profile;profile.village.iron=profile.village.bounds=true;
        auto renderPinned=[&](bool valid,bool border){
            draws.clear();VillageFrames zones;
            zones.pins(ui,ray,ui.w,ui.h,.5f,client.p,profile);
            assert(zones.managed(109)==valid && zones.count==int(valid));
            assert(draws.contains(0x63dac5)==valid && draws.contains(0xffbd51)==valid);
            assert(draws.contains(profile.residentColor)==border);
            if(valid){
                auto n=draws.at(0x63dac5).size();
                zones.draw(ui,ray,ui.w,ui.h,.5f,row.area,profile);
                assert(draws.at(0x63dac5).size()==n);
            }
        };
        renderPinned(true,true);row.box=false;renderPinned(true,false);
        row.box=true;profile.village.residentBox=false;renderPinned(true,false);
        row.key.id=302;renderPinned(false,false);
        row.key.id=301;client.p.a.hidden=true;renderPinned(false,false);
        client.p.a.hidden=false;list.clear();draws.clear();fringe.clear();ui.flushes=0;
        std::cout<<"PASS: pinned village and iron areas, per-villager and master visibility, deduplication, hidden and stale identities\n";
    }
    {
        auto& screen=ui.mScreenContext;
        Layout routeStyle;
        routeStyle.villageLine=routeStyle.tools.showChiefBed=true;
        routeStyle.tools.farmRange=false;
        {
            Target soil{0,0,0,-6};
            ExtraData plants;
            region.blocks[{0,1,-6}]={"minecraft:wheat"};
            region.blocks[{1,1,-6}]={"minecraft:carrots"};
            plants.mark(35,0,1,-6,0x7cff68);plants.mark(35,1,1,-6,0x7cff68);
            plants.mark(35,30,1,-6,0x7cff68);
            int initial=region.reads;
            auto const& frames=cropFramesFor(plants,soil,region);
            assert(frames[0]==Preferences::WheatFrame && frames[1]==Preferences::CarrotFrame && frames[2]==0);
            cropFramesFor(plants,soil,region);assert(region.reads==initial+2);
            region.blocks.erase({0,1,-6});region.blocks.erase({1,1,-6});
        }
        BlockPos foot{1,0,-7};
        region.blocks[head]={"minecraft:red_bed",1,foot};
        region.blocks[foot]={"minecraft:red_bed",0,head};
        auto testRoute=[&](int path,int kind,int width,bool dedup=false){
            Preview p{};
            p.target=actor;
            routeStyle.villageWidth=width;
            unsigned rgb=0xff5147;
            if(kind==22){
                auto& r=p.resident.emplace();r.rank=2;r.state=village::State::Resident;
                p.extra.marks.push_back({kind,0,0,-7,extra::centreOnChiefBed});
                rgb=routeStyle.chiefBedColor;
            }else{
                for(int i=0;i<32;++i){
                    int x=(i/8)%2?7-i%8:i%8;
                    p.extra.marks.push_back({kind,x-4,0,-11+i/8,rgb});
                }
            }
            draws.clear();fringe.clear();ui.flushes=0;screen.batches=0;screen.data.clear();
            mce::MaterialPtr::available=path==1;mce::MaterialPtr::solidAvailable=path==2;
            routeMarks(ui,ray,ui.w,ui.h,.5f,p,extra::bit(kind),routeStyle,region,
                       dedup?std::optional<Target>{pillow}:std::nullopt,false);
            assert(!screen.currentShaderColor);
            if(dedup)assert(draws.empty() && !screen.batches && !ui.flushes);
            else if(path==0)assert(!screen.batches && draws.contains(rgb) && ui.flushes==1);
            else{
                assert(draws.empty() && !ui.flushes && screen.batches && !screen.data.empty());
                if(path==1)assert(screen.batches==1);
                if(kind==35){
                    assert(!screen.data.empty() && screen.data.size()<=32*HarvestOverlay::verticesPerPlant && screen.data.size()%HarvestOverlay::verticesPerPlant==0);
                    auto split=screen.data.size()/2;
                    for(size_t i=0;i<screen.data.size();++i){
                        auto const& v=screen.data[i];
                        assert(v.color==(i<split?0x10231e:rgb));
                        assert(std::abs(v.opacity-1.f)<.001f);
                    }
                }else for(auto const& v:screen.data)assert(v.color==rgb);
            }
        };
        for(int path:{0,1,2})for(int width:{1,2,3,4}){
            for(int kind:{11,19,22,35})testRoute(path,kind,width);
            testRoute(path,22,width,true);
        }
        mce::MaterialPtr::available=mce::MaterialPtr::solidAvailable=false;
        region.blocks.clear();draws.clear();fringe.clear();ui.flushes=0;
        std::cout<<"PASS: 60 ordinary HUD route, crop and V2 chief pillow draws on all three paths including deduplication\n";
    }
    size_t rectangles=0,frames=0,worst=0,edges=0,peakTotal=0;
    VillageMotion animation;
    auto render=[&](float pixel=.5f,VillageMotion* motion=nullptr){
        draws.clear();fringe.clear();ui.flushes=0;
        if(!tracking)return;
        auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,pixel,shot);
        villageLine(canvas,selection,region,&client.p.a,motion);
        assert(ui.flushes==!draws.empty());
        size_t n=0;
        for(auto const& [c,b]:draws)n+=b.size();
        assert(fringe.size()<=n+12);
        edges+=fringe.size();peakTotal=std::max(peakTotal,n+fringe.size());
        ++frames;rectangles+=n;worst=std::max(worst,n);
    };
    for(int side=0;side<4;++side){
        BlockPos foot{(side==0)-(side==1),0,-7+(side==2)-(side==3)};
        Target toe{0,foot.x,0,foot.z};
        region.blocks.clear();
        region.blocks[head]={"minecraft:red_bed",1,foot};
        region.blocks[foot]={"minecraft:red_bed",0,head};
        region.blocks[job]={"minecraft:barrel"};
        assert(village::bedHead(region,head)==head && village::bedHead(region,foot)==head);
        for(auto source:{toe,pillow,actor,station}){
            std::vector<RectangleArea> baseOutline;
            for(int rank:{1,2,0}){
                SiteFrame f;
                if(source==actor)f.show(client,source,109,style,{station,toe},false,rank);
                else f.show(client,source,109,style,{},source!=station,rank);
                render();
                assert(markedBed(client,foot)==(source==toe));
                assert(markedBed(client,head)==(source==pillow));
                assert(draws.count(rank==1?style.chiefColor:style.residentColor));
                assert(draws.count(SiteSelection::green)==(source==actor || source==station));
                assert(draws.count(style.villageColor)==(source!=station && rank!=1));
                bool chief=source!=station && rank==1;
                assert(draws.count(SiteSelection::gold)==chief);
                assert(draws.count(VillageCanvas::crownInk)==chief && draws.count(VillageCanvas::crownGold)==chief);
                assert(draws.count(VillageCanvas::crownLight)==chief);
                assert(draws.size()==1u+(source!=station)+(source==actor || source==station)+3*chief);
                if(source!=station){
                    auto const& shape=draws.at(chief?style.chiefBedColor:style.villageColor);
                    if(chief)baseOutline=shape;
                    else assert(baseOutline==shape);
                }
                // Projection from the physical camera and a different UI scale.
                shot.owner=&client;shot.eye=ray.eye;shot.forward=ray.direction;
                shot.when=Clock::now();shot.right={1,0,0};shot.up={0,1,0};shot.zoom=1.1f;
                render(.25f);
                assert(draws.count(rank==1?style.chiefColor:style.residentColor) && draws.count(SiteSelection::green)==(source==actor || source==station));
                assert(draws.count(style.villageColor)==(source!=station && rank!=1));
                shot={};
            }
        }
        for(int width=1;width<=4;++width)for(auto scale:{.25f,.5f,1.f}){
            auto custom=style;custom.chiefBedColor=0x37ac9b;custom.villageWidth=width;
            for(auto centre:{head,foot}){
                auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,scale,shot);
                ExtraMark mark{22,centre.x,centre.y,centre.z,extra::centreOnChiefBed};
                auto generic=mark;generic.rgb=extra::centreTint;
                for(auto source:{toe,pillow,actor}){
                    SiteFrame f;
                    if(source==actor)f.show(client,source,109,custom,{station,toe},false,1);
                    else f.show(client,source,109,custom,{},true,1);
                    std::optional<Target> painted;
                    draws.clear();fringe.clear();
                    villageLine(canvas,selection,region,&client.p.a,nullptr,&painted);
                    assert(painted==pillow && draws.contains(custom.chiefBedColor) && draws.contains(VillageCanvas::crownInk));
                    auto once=draws;auto aa=fringe;
                    for(auto m:{mark,generic}){
                        auto overlay=VillageCanvas::create(ui,ray,ui.w,ui.h,scale,shot);
                        assert(centrePillow(overlay,m,0,region,painted,custom));
                        assert(draws==once && fringe==aa && !overlay.marks);
                    }
                }
                // Inspect V2: a separate ordinary bed can coexist with the V1 landmark.
                draws.clear();fringe.clear();
                std::optional<Target> other=Target{0,9,0,-7};
                assert(!centrePillow(canvas,generic,0,region,other,custom));
                assert(draws.empty() && fringe.empty());
                assert(centrePillow(canvas,mark,0,region,other,custom));
                assert(draws.size()==1 && draws.contains(custom.chiefBedColor));
                auto standalone=draws.at(custom.chiefBedColor);
                draws.clear();fringe.clear();
                SiteFrame chief;
                chief.show(client,pillow,0,custom,{},true,1);
                villageLine(canvas,selection,region,nullptr);
                assert(standalone==draws.at(custom.chiefBedColor));
                draws.clear();fringe.clear();
                auto missing=mark;missing.x+=32;
                assert(centrePillow(canvas,missing,0,region,{},custom) && draws.empty());
                auto old=generic;old.x+=32;
                assert(!centrePillow(canvas,old,0,region,pillow,custom));
                old.id=19;assert(!centrePillow(canvas,old,0,region,pillow,custom));
            }
        }
        region.blocks.erase(head);assert(!village::bedHead(region,foot));
        region.blocks[head]={"minecraft:blue_bed",1,foot};assert(!village::bedHead(region,foot));
        region.blocks[head]={"minecraft:red_bed",1,job};assert(!village::bedHead(region,foot));
    }
    std::cout<<"PASS: 288 head / foot / V1 selections with confirmed and legacy centre markers, 96 separate V2 landmarks, custom pillow colours and absent blocks\n";
    assert(frames==96);
    {
        auto style1=style;style1.villageWidth=1;style1.chiefBedColor=0xff4f4f;
        BlockPos foot{1,0,-7};
        region.blocks[head]={"minecraft:red_bed",1,foot};
        region.blocks[foot]={"minecraft:red_bed",0,head};
        region.blocks[job]={"minecraft:barrel"};
        auto nearby=ExtraMark{22,head.x-1,head.y,head.z,extra::centreTint};
        auto confirmed=ExtraMark{22,head.x,head.y,head.z,extra::centreOnChiefBed};
        assert(!style1.tools.showChiefBed);
        for(int rank:{0,1,2,3,18})for(bool on:{false,true})for(bool resident:{false,true}){
            assert(!showSecondaryPillow(on,resident,rank,nearby));
            assert(showSecondaryPillow(on,resident,rank,confirmed)==(on && resident && rank>1));
        }
        for(bool allow:{false,true})for(int width:{1,2,3,4}){
            style1.villageWidth=width;
            style1.tools.showChiefBed=allow;
            for(int rank:{1,2,3})for(bool reduced:{false,true})for(float pixel:{.25f,1.f/3,.5f,1.f}){
                SiteFrame f;auto ordinary=Target{0,-2,0,-8};
                region.blocks[{-2,0,-8}]={"minecraft:blue_bed",1,{-1,0,-8}};
                f.show(client,actor,109,style1,{station,rank==1?pillow:ordinary},false,rank);
                auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,pixel,shot);
                canvas.lightFrames=reduced;
                assert(f.current.width==width);
                draws.clear();fringe.clear();ui.flushes=0;
                std::optional<Target> painted;
                villageLine(canvas,f.current,region,&client.p.a,nullptr,&painted);
                assert(painted==(rank==1?pillow:ordinary));
                auto mask=villageRouteMask(extra::all,painted && f.current.chief);
                assert(extra::enabled(mask,19) && extra::enabled(mask,22)==(rank!=1));
                if(extra::enabled(mask,22) && showSecondaryPillow(allow,true,rank,confirmed))
                    assert(centrePillow(canvas,confirmed,0,region,painted,style1));
                assert(ui.flushes>0 && !draws.empty() && !draws.contains(extra::centreTint));
                bool chief=draws.contains(style1.chiefBedColor),crown=draws.contains(VillageCanvas::crownGold);
                bool other=draws.contains(style1.villageColor),work=draws.contains(style1.jobColor);
                assert(work && draws.contains(f.current.person));
                assert(crown==(rank==1) && chief==(rank==1 || allow) && other==(rank!=1));
            }
        }
        std::cout<<"PASS: 192 draws across 4 widths, adjacent orange centre hidden, V1 crown preserved, V2/V3 separate opt-in chief bed, own links unaffected\n";
    }
    std::cout<<"HUD frames "<<frames<<" solid fills "<<rectangles<<" peak solids "<<worst
             <<" edge fills "<<edges<<" peak combined "<<peakTotal<<"\n";
    // Separate the opaque geometry budget from the optional extra edge pass.
    // Previous default-width run had 62,424 total fills, peak 1,160.
    // Budget the same 96 camera/target samples, including the AA pass.
    assert(rectangles<28000 && worst<540);
    assert(edges>0 && edges<26000 && peakTotal<1000 && rectangles+edges<53000);
    {
        SiteFrame f;
        f.show(client,actor,109,style,{station,pillow},false,1);
        auto paint=[&](bool slow){
            draws.clear();fringe.clear();ui.flushes=0;
            auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,.5f,shot);
            canvas.lightFrames=slow;
            villageLine(canvas,selection,region,&client.p.a);
            assert(ui.flushes==1 && draws.contains(style.chiefBedColor) && draws.contains(VillageCanvas::crownGold));
            size_t n=0;for(auto const& [id,rects]:draws)n+=rects.size();
            return std::pair{n,fringe.size()};
        };
        auto full=paint(false),light=paint(true);
        assert(full.first==light.first && light.second>0 && light.second<full.second && paint(false)==full);
        std::cout<<"PASS: same core count, antialiased links, edge fills "<<full.second<<" -> "<<light.second<<" and restored after recovery\n";
    }
    // A real frame clock is deliberately not used for the entrance sequence.
    // The two physical hit positions always represent the same bed.
    BlockPos foot{1,0,-7}; Target toe{0,1,0,-7};
    region.blocks[head]={"minecraft:red_bed",1,foot};
    region.blocks[foot]={"minecraft:red_bed",0,head};
    {
        auto custom=style;
        for(int i=0;i<5;++i)custom.linkColor(i)=0x112288+10*i;
        for(int rank:{1,4}){
            SiteFrame f;
            f.show(client,actor,109,custom,{station,pillow},false,rank);
            render();
            for(int i=0;i<5;++i)
                assert(draws.count(custom.linkColor(i))==(i==4 || i==(rank==1?1:0) || i==(rank==1?3:2)));
        }
        std::cout<<"PASS: five independently selectable custom colors, V1 and ordinary villager, paired blocks and links\n";
    }
    {
        // Same HUD, switch V1 -> ordinary resident with an entirely different
        // bed, then lose the second claim. No trace of the old pillow may remain.
        BlockPos otherHead{-3,0,-7},otherFoot{-4,0,-7};
        region.blocks[otherHead]={"minecraft:red_bed",1,otherFoot};
        region.blocks[otherFoot]={"minecraft:red_bed",0,otherHead};
        Target other{0,-3,0,-7};
        auto custom=style;custom.transition=0;
        SiteFrame leader;leader.show(client,actor,109,custom,{station,pillow},false,1);
        render();assert(draws.contains(VillageCanvas::crownLight));
        auto original=draws.at(style.chiefBedColor);
        client.p.a.runtime=110;
        auto ordinary=forEntity(0,110);
        SiteFrame resident;resident.show(client,ordinary,110,custom,{station,other},false,2);
        render();assert(!draws.contains(VillageCanvas::crownLight) && !draws.contains(style.chiefBedColor));
        assert(draws.at(style.villageColor)!=original && draws.contains(style.jobColor));
        auto own=draws;region.blocks.erase(head);
        render();assert(draws==own); // The chief's pillow did not participate in either pass.
        region.blocks.erase(otherHead);
        render();assert(!draws.contains(style.villageColor) && draws.contains(style.jobColor));
        region.blocks.erase(otherFoot);region.blocks[head]={"minecraft:red_bed",1,foot};
        client.p.a.runtime=109;
        std::cout<<"PASS: switching village members never carries over the previous pillow or crown\n";
    }
    auto start=Clock::now();
    auto at=[&](int ms){selection.sampled=start+std::chrono::milliseconds(ms);};
    auto size=[](){
        size_t n=0;for(auto const& [tint,rs]:draws)n+=rs.size();return n;
    };
    auto selectSite=[&](Target target,int mode,int rank=1,uint64_t id=109){
        style.transition=mode;SiteFrame f;
        if(target==actor)f.show(client,target,id,style,{station,pillow},false,rank);
        else f.show(client,target,id,style,{},target!=station,rank);
    };
    for(int mode:{0,1,2}){
        animation={};selectSite(toe,mode);at(0);
        region.chunks=region.reads=0;render(.5f,&animation);
        assert(region.chunks==2 && region.reads==2);
        assert(draws.contains(SiteSelection::gold) && draws.contains(style.chiefColor));
        auto first=size();
        selectSite(pillow,mode);at(80);
        region.chunks=region.reads=0;render(.5f,&animation);
        assert(region.chunks==1 && region.reads==1);
        if(mode){
            assert(animation.bed.key==pillow && animation.bed.start==start);
            auto f=animation.bed.reveal(selection,pillow);
            assert(f>0.f && f<1.f);
        }else assert(!animation.bed.active);
        at(166);render(.5f,&animation);
        assert((animation.bed.reveal(selection,pillow)==1.f)==(mode!=2));
        at(311);render(.5f,&animation);
        auto end=size();
        assert(animation.bed.reveal(selection,pillow)==1.f);
        assert(mode?first!=end:first==end);
        render();assert(size()==end);
        // Same target, same actor, next tick: no replay or looping pulse.
        for(int i=0;i<180;++i){at(320+10*i);render(.5f,&animation);assert(size()==end);}
    }
    selectSite(actor,1);at(2170);render(.5f,&animation);
    assert(animation.bed.reverse && animation.bed.start==selection.sampled);
    assert(animation.job.active && animation.job.key==station);
    auto jobStart=animation.job.start;
    selectSite(actor,1,2);at(2194);render(.5f,&animation);
    assert(animation.bed.start==jobStart && animation.job.start==jobStart);
    assert(!draws.contains(SiteSelection::gold) && !draws.contains(VillageCanvas::crownGold));
    region.blocks.erase(head);at(2200);render(.5f,&animation);
    assert(!animation.bed.active && !draws.count(style.villageColor));
    assert(animation.job.active && animation.job.start==jobStart);
    region.blocks[head]={"minecraft:red_bed",1,foot};at(2240);render(.5f,&animation);
    assert(animation.bed.start==selection.sampled && animation.job.start==jobStart);
    selectSite(pillow,1,2,110);at(2260);render(.5f,&animation);
    assert(animation.bed.runtime==110 && !draws.count(style.residentColor) && !animation.job.active);
    assert(animation.bed.start==selection.sampled);
    at(2900);render(.5f,&animation);assert(animation.bed.start==selection.sampled);
    // The projected arrow must grow in the same direction even as the two
    // endpoints move in depth. The middle of a screen line is not its 3D midpoint.
    for(auto depths:{std::pair{1.f,120.f},std::pair{120.f,1.f}}){
        float prev=0;
        for(int j=1;j<=10;++j){
            VillageStroke mesh{{1,0,0},{0,1,0},{0,0,-1},.001f};
            mesh.segment({0,0,-depths.first},{depths.second,0,-depths.second},4,true,j*.1f);
            assert(mesh.count==12);
            auto b=mesh.vertices[2];
            float u=b.x/(-b.z)-.002f;
            assert(std::abs(u-j*.1f)<.0002f && u>prev);
            prev=u;
        }
    }
    // Exact horizontal/vertical strokes are already crisp. Check the actual
    // four settings at fractional scales and verify that they stay distinct.
    for(float scale:{1.f,.5f,.333333f,.25f}){
        LinkWeight prev{};
        assert(linkWeight(1).line==1.f && linkWeight(1).frame==1.25f && linkWeight(1).person==1.5f);
        assert(linkWeight(2).line==1.55f && linkWeight(3).line==2.75f && linkWeight(4).line==3.75f);
        for(int level=1;level<=4;++level){
            auto weight=linkWeight(level);
            assert(weight.person>prev.person && weight.frame>prev.frame && weight.line>prev.line);
            prev=weight;
            for(float thickness:{weight.line,weight.frame,weight.person})for(bool vertical:{false,true}){
                auto c=VillageCanvas::create(ui,ray,ui.w,ui.h,scale,shot);
                Vec3 a=vertical?Vec3{0,-1,-4}:Vec3{-1,0,-4};
                Vec3 b=vertical?Vec3{0,1,-4}:Vec3{1,0,-4};
                c.mesh.segment(a,b,thickness);
                draws.clear();fringe.clear();c.submit(0xccdd33);
                assert(fringe.empty() && draws.at(0xccdd33).size()==1);
                auto const& r=draws.at(0xccdd33).front();
                float width=vertical?r.x1-r.x0:r.y1-r.y0;
                assert(std::abs(width/scale-thickness)<.002f);
            }
        }
    }
    std::cout<<"PASS: 96 axis-aligned width and single-fill checks at four scales\n";
    // Thick-stroke batching must not punch gaps along any slope. Sample
    // sub-pixel centre points on each projected segment at every UI scale.
    for(float scale:{1.f,.5f,.333333f,.25f})for(int px=1;px<=4;px++)for(int i=0;i<48;++i){
        float angle=(i+.15f)*.130899694f;
        auto c=VillageCanvas::create(ui,ray,ui.w,ui.h,scale,shot);
        float vx=std::cos(angle)*220,vy=std::sin(angle)*220;
        float dx=vx/c.focal,dy=vy/c.focal;
        c.mesh.segment({-dx,-dy,-1},{dx*5,dy*5,-5},linkWeight(px).line);
        draws.clear();fringe.clear();c.submit(0xffee33);
        auto const& cover=draws.at(0xffee33);
        assert(!cover.empty() && cover.size()<=128);
        assert(fringe.size()==cover.size());
        for(size_t n=0;n<cover.size();++n){
            auto const& outer=fringe[n];auto const& core=cover[n];
            assert(outer.x0<=core.x0 && outer.x1>=core.x1 && outer.y0<=core.y0 && outer.y1>=core.y1);
            assert(outer.x1-core.x1<=1.01f*scale && outer.y1-core.y1<=1.01f*scale);
        }
        for(int j=-110;j<=110;++j){
            float x=ui.w*.5f+vx*j/110.f, y=ui.h*.5f-vy*j/110.f;
            bool covered=false;
            for(auto const& rect:cover)if(x>=rect.x0 && x<=rect.x1 && y>=rect.y0 && y<=rect.y1){
                covered=true;break;
            }
            assert(covered);
        }
    }
    std::cout<<"PASS: continuous opaque core and bounded antialiasing on 768 combinations of thickness, slope and scale\n";
    {
        auto& screen=ui.mScreenContext;
        auto check=[&](Layout const& l,bool useMesh,unsigned roles,float pixel,bool slow=false){
            draws.clear();fringe.clear();ui.flushes=screen.batches=0;screen.data.clear();
            auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,pixel,{});
            canvas.lightFrames=slow;
            SiteFrame f;
            if(roles==1)f.show(client,actor,109,l);
            if(roles==2)f.show(client,pillow,0,l,{},true,0);
            if(roles==3)f.show(client,actor,109,l,{station,pillow},false,1);
            region.chunks=region.reads=0;
            villageLine(canvas,f.current,region,roles==2?nullptr:&client.p.a);
            assert(canvas.marks==roles && canvas.batched==useMesh && !canvas.batch);
            assert(region.reads==roles-1 && region.chunks==roles-1);
            bool plain=useMesh && !mce::MaterialPtr::available && mce::MaterialPtr::solidAvailable;
            assert(canvas.solidBatch==plain && !screen.currentShaderColor);
            if(plain)assert(screen.batches>0 && screen.batches<=18);
            else assert(screen.batches==unsigned(useMesh));
            if(!useMesh){
                assert(ui.flushes==1 && !draws.empty() && screen.data.empty());
                return size()+fringe.size();
            }
            assert(draws.empty() && fringe.empty() && ui.flushes==0);
            assert(!screen.data.empty() && screen.data.size()<=VillageBatch::capacity);
            std::map<unsigned,int> colors;
            for(auto const& v:screen.data)++colors[v.color];
            if(roles==3){
                assert(colors.contains(l.chiefColor) && colors.contains(l.chiefBedColor) && colors.contains(l.jobColor));
                assert(colors.contains(VillageCanvas::crownGold) && colors.contains(VillageCanvas::crownLight));
            }
            return screen.data.size()/4;
        };
        Layout custom;
        custom.chiefColor=0x43d6ff;custom.residentColor=0x3dff70;custom.chiefBedColor=0xff4f4f;
        custom.jobColor=0xee85ff;custom.villageColor=0x3897ff; // Default blue now belongs to a site.
        for(int kind:{0,1,2})for(int width:{1,2,3,4})for(float scale:{1.f,.5f,1.f/3,.25f}){
            custom.village.style=kind;custom.villageWidth=width;
            mce::MaterialPtr::available=true;check(custom,true,3,scale);
            mce::MaterialPtr::available=false;check(custom,false,3,scale);
        }
        custom.village.style=0;
        std::cout<<"PASS: 96 V1 draws across 3 styles, 4 widths, 4 scales and both render paths\n";
        for(int level:{1,2,3,4}){
            custom.villageWidth=level;
            size_t fills=0,native=0,maximum=0;
            for(float scale:{1.f,.5f,1.f/3,.25f})for(bool slow:{false,true}){
                for(unsigned roles:{1,2,3}){
                    mce::MaterialPtr::available=false;
                    auto fallback=check(custom,false,roles,scale,slow);
                    mce::MaterialPtr::available=true;
                    auto quads=check(custom,true,roles,scale,slow);
                    if(roles==3){fills+=fallback;native+=quads;maximum=std::max(maximum,quads);}
                }
            }
            assert(native<fills && maximum<=139);
            std::cout<<"HUD tier "<<level<<", 8 full selections: "<<fills<<" rectangle calls -> 8 mesh submissions, "
                     <<native<<" total quads, peak "<<maximum<<"\n";
        }
        screen.projection.enabled=false;check(custom,false,3,.5f);screen.projection.enabled=true;
        screen.projection.matrix.values[2][3]=1;check(custom,false,3,.5f);screen.projection.matrix.values[2][3]=0;
        mce::MaterialPtr::solidAvailable=true;
        for(int kind:{0,1,2})for(int width:{1,2,3,4})for(float scale:{1.f,.5f,1.f/3,.25f}){
            custom.village.style=kind;custom.villageWidth=width;
            mce::MaterialPtr::available=true;
            auto quads=check(custom,true,3,scale);
            auto reference=screen.data;
            mce::MaterialPtr::available=false;
            assert(check(custom,true,3,scale)==quads);
            // Same corners, RGB and integrated edge coverage as the gradient.
            auto summarize=[](auto const& vertices,bool flat){
                std::multiset<std::tuple<float,float,unsigned,float>> corners;
                for(size_t i=0;i<vertices.size();i+=4){
                    float mean=(vertices[i].opacity+vertices[i+1].opacity)*.5f;
                    for(int j=0;j<4;++j){
                        auto v=vertices[i+j];
                        if(flat)assert(v.opacity==mean && (mean==1.f || mean==.5f));
                        corners.emplace(v.x,v.y,v.color,mean);
                    }
                }
                return corners;
            };
            assert(summarize(reference,false)==summarize(screen.data,true));
        }
        screen.projection.enabled=false;check(custom,false,3,.5f);screen.projection.enabled=true;
        screen.projection.matrix.values[2][3]=1;check(custom,false,3,.5f);screen.projection.matrix.values[2][3]=0;
        {
            screen.batches=0;screen.data.clear();
            VillageBatch many(ui);
            for(int j=0;j<8192;++j)many.rectangle(1,2,2,3,0xcc7020);
            many.flush();
            assert(screen.batches>1 && screen.batches<128 && screen.data.size()==8192*4);
            assert(!screen.currentShaderColor);
        }
        std::cout<<"PASS: 48 plain-fill comparisons, projection rejection, bounded groups and shader restore\n";
        mce::MaterialPtr::solidAvailable=false;
        mce::MaterialPtr::available=true;
        // Test the true mesh path independently of the rectangle fallback.
        for(float scale:{1.f,.5f,1.f/3,.25f})for(int level:{1,2,3,4})for(int i=0;i<48;++i){
            auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,scale,{});
            VillageBatch batch(ui);canvas.batch=&batch;
            float angle=i*.130899694f;
            float x=std::cos(angle)*220/canvas.focal,y=std::sin(angle)*220/canvas.focal;
            float width=linkWeight(level).line;
            canvas.mesh.segment({-x,-y,-1},{x*5,y*5,-5},width);
            canvas.submit(0x8080aa);canvas.flush();
            assert(canvas.batched && screen.data.size()==12 && batch.count==12);
            auto const& verts=screen.data;
            auto length=[&](int i,int j){
                return std::hypot(verts[i].x-verts[j].x,verts[i].y-verts[j].y)/scale;
            };
            // Solid core plus half of each linear fringe is the requested width.
            float core=length(0,1),fringeA=length(4,5),fringeB=length(8,9);
            assert(core>.497f && std::abs(core+(fringeA+fringeB)*.5f-width)<.003f);
            for(int n=0;n<12;n+=4){
                auto a=verts[n],b=verts[n+1],c=verts[n+2],d=verts[n+3];
                assert(a.opacity==d.opacity && b.opacity==c.opacity);
                assert(a.opacity+b.opacity==(n==0?2.f:1.f));
                assert((b.x-a.x)*(d.y-a.y)-(b.y-a.y)*(d.x-a.x)<0);
            }
        }
        mce::MaterialPtr::available=false;
        std::cout<<"PASS: 768 mesh widths and winding checks, 96 live selections, custom RGB classification and fallback\n";
    }
    std::cout<<"PASS: continuous pillow hit, 540 steady frames, motion off/fast/soft, V1 transfer, POI loss, projected growth and block lookup budget\n";
    for(int entry=0;entry<3;++entry){
        clearSite();render();assert(draws.empty());
        SiteFrame f;
        f.show(client,actor,109,style);
        render();assert(draws.size()==1 && draws.count(SiteSelection::blue));
        client.p.a.alive=false;render();assert(draws.empty());
        client.p.a.alive=true;client.p.a.dim=1;render();assert(draws.empty());
        client.p.a.dim=0;
        ray.direction={0,0,1};render();assert(draws.empty());
        ray.direction={0,0,-1};
        f.show(client,station,0,style);
        render();assert(draws.size()==1 && draws.count(SiteSelection::green));
        clearSite();render();assert(draws.empty());
    }
    // Reject stale camera matrices, including a stale free camera in another world.
    shot.owner=&client;shot.eye={6,2,4};shot.forward={0,0,1};
    shot.right={-1,0,0};shot.up={0,1,0};shot.when=Clock::now()-std::chrono::seconds(1);
    auto c=VillageCanvas::create(ui,ray,ui.w,ui.h,.5f,shot);
    assert(c.eye.x==0 && c.mesh.forward.z==-1);
    c.mesh.segment({-20,-12,3},{9,6,-12},4.f,true);
    c.submit(0x123456);
    assert(draws[0x123456].size()<=3*128);
    // A pinned pair must stay on the same physical points as the camera moves
    // off target and the FOV changes. No village tracking or fallback matrix.
    ray=sightLine(0,actor,{0,1.7,0},{0,0,-1},6.);
    ray.direct.reset();
    client.p.a.type="minecraft:creaking";
    BlockPos heartPos{-2,1,-6};
    region.blocks[heartPos]={"minecraft:creaking_heart"};
    ExtraData d;
    constexpr unsigned amber=0xffad45;
    d.mark(22,heartPos.x,heartPos.y,heartPos.z,amber);
    Target selected=actor;
    auto heartDraw=[&](){
        draws.clear();
        CreakingFrame heart;
        heart.draw(ui,ray,ui.w,ui.h,.5f,region,selected,client.p.a,d,style);
    };
    heartDraw();assert(heartTracking && draws.empty());
    frame={};frame.owner=&client;frame.forward={0,0,-1};frame.right={1,0,0};frame.up={0,1,0};
    auto hit=[&](float px,float py){
        for(auto const& r:draws.at(amber))
            if(r.x0-1<=px && r.x1+1>=px && r.y0-1<=py && r.y1+1>=py)return true;
        return false;
    };
    for(float zoom:{.65f,1.1f,1.9f})for(float x:{-1.f,0.f,1.f}){
        frame.zoom=zoom;frame.eye={x,1.7,0};frame.when=Clock::now();
        heartDraw();assert(draws.size()==2 && draws.count(amber) && draws.count(0xffcb70));
        float f=ui.h*.5f*zoom;
        assert(hit(ui.w*.5f+(-2.034f-x)*f/6.034f,ui.h*.5f-(2.034f-1.7f)*f/6.034f));
        assert(hit(ui.w*.5f+(3-x)*f/8,ui.h*.5f-(1.95f+.078f+.035f-1.7f)*f/8));
    }
    frame.when-=std::chrono::seconds(1);heartDraw();assert(draws.empty());
    frame.owner=nullptr;frame.when=Clock::now();heartDraw();assert(draws.empty());
    frame.owner=&client;region.blocks[heartPos]={"minecraft:stone"};
    heartDraw();assert(draws.size()==1 && draws.count(0xffcb70));
    selected={0,-2,1,-6};d={};peek::heart::send(d,{peek::heart::State::Linked,109});
    heartDraw();assert(draws.empty() && !heartTracking);
    region.blocks[heartPos]={"minecraft:creaking_heart"};
    heartDraw();heartDraw();assert(draws.size()==2 && draws.count(amber) && draws.count(0xffcb70));
    style.creakingColor=0x44a8a9;style.heartColor=0xdeaabb;
    for(int i=1;i<=4;++i){
        style.villageWidth=i;frame.when=Clock::now();
        heartDraw();
        assert(draws.size()==2 && draws.contains(style.creakingColor) && draws.contains(style.heartColor));
        selected=actor;d={};d.mark(22,heartPos.x,heartPos.y,heartPos.z,amber);
        heartDraw();assert(draws.size()==2 && draws.contains(style.creakingColor) && draws.contains(style.heartColor));
        selected={0,-2,1,-6};d={};peek::heart::send(d,{peek::heart::State::Linked,109});
    }
    std::cout<<"PASS: rank 1 crown only, custom heart and body colors in both directions and all widths\n";
    {
        // Compare the actual vertices (or fallback rectangles) for identical
        // mob bounds and block shapes. Only the identity and source IDs differ.
        auto saved=style;
        Target tree{0,heartPos.x,heartPos.y,heartPos.z};
        style.villageLine=true;style.creakingLine=true;style.transition=0;
        style.residentColor=style.creakingColor;style.jobColor=style.heartColor;
        frame.zoom=1.25f;frame.eye={0,1.7,0};
        auto& screen=ui.mScreenContext;
        auto reset=[&](){
            draws.clear();fringe.clear();ui.flushes=0;screen.batches=0;screen.data.clear();
            region.reads=region.chunks=0;
        };
        unsigned pairs=0;
        for(bool batch:{false,true})for(bool reverse:{false,true})for(int line:{0,1,2})
        for(int width:{1,2,3,4})for(float pixel:{.25f,1.f/3,.5f,1.f})
        for(bool box:{false,true})for(bool reduced:{false,true}){
            mce::MaterialPtr::available=batch;
            style.village.style=line;style.village.residentBox=box;style.villageWidth=width;
            selected=reverse?tree:actor;ray.direct=selected;
            auto pair=[&](){
                d={};
                if(reverse)peek::heart::send(d,{peek::heart::State::Linked,109});
                else d.mark(22,tree.x,tree.y,tree.z,amber);
            };
            pair();
            region.blocks[heartPos]={"minecraft:lectern"};
            client.p.a.type="minecraft:villager_v2";
            reset();frame.when=Clock::now();
            {
                SiteFrame f;f.show(client,selected,109,style,{tree,{}});
                assert(f.selected);
                auto canvas=VillageCanvas::create(ui,ray,ui.w,ui.h,pixel,frame);
                canvas.lightFrames=reduced;
                villageLine(canvas,f.current,region,&client.p.a);
                assert(canvas.marks==(box?3u:2u));
            }
            auto boxes=draws;auto glow=fringe;auto vertices=screen.data;
            assert(batch?!vertices.empty():!boxes.empty());
            clearSite();reset();
            region.blocks[heartPos]={"minecraft:creaking_heart"};
            client.p.a.type="minecraft:creaking";
            style.villageLine=false; // J must not disable the separate heart switch.
            {
                frame.when=Clock::now();
                CreakingFrame heart;
                heart.draw(ui,ray,ui.w,ui.h,pixel,region,selected,client.p.a,d,style,reduced);
            }
            assert(region.reads==1 && region.chunks==1);
            assert(screen.batches==unsigned(batch) && ui.flushes==unsigned(!batch));
            assert(vertices==screen.data && boxes==draws && glow==fringe);
            assert(markedHeart(client,region,heartPos)==reverse);
            style.villageLine=true;
            ++pairs;
        }
        assert(pairs==768);
        mce::MaterialPtr::available=false;
        assert(markedHeart(client,region,heartPos));
        assert(!markedHeart(client,region,{heartPos.x+1,heartPos.y,heartPos.z}));
        IClientInstance otherClient;
        assert(!markedHeart(otherClient,region,heartPos));
        region.dim=1;assert(!markedHeart(client,region,heartPos));region.dim=0;
        region.blocks[heartPos]={"minecraft:stone"};assert(!markedHeart(client,region,heartPos));
        region.blocks[heartPos]={"minecraft:creaking_heart"};
        heartHit.when-=std::chrono::seconds(1);assert(!markedHeart(client,region,heartPos));
        frame.when=Clock::now();ray.direct.reset();heartDraw();
        assert(!markedHeart(client,region,heartPos) && draws.size()==2);
        // Heart animation is keyed by the actual target, live creature and direction.
        for(int mode:{1,2}){
            VillageMotion ticks;
            style.transition=mode;
            auto drawTick=[&](bool slow=false){
                frame.when=Clock::now();
                draws.clear();CreakingFrame heart{&ticks};
                heart.draw(ui,ray,ui.w,ui.h,.5f,region,selected,client.p.a,d,style,slow);
            };
            drawTick();
            assert(ticks.job.active && ticks.job.key==tree && !ticks.job.reverse && ticks.resident.active);
            auto beginning=draws;
            ticks.job.start-=std::chrono::seconds(1);ticks.resident.start-=std::chrono::seconds(1);
            drawTick();assert(draws!=beginning);
            auto stable=draws;drawTick();assert(stable==draws);
            auto old=selected;auto savedData=d;
            selected=actor;d={};d.mark(22,tree.x,tree.y,tree.z,amber);drawTick();
            assert(ticks.job.reverse && ticks.job.key==tree && ticks.job.active);
            drawTick(true);assert(!ticks.job.active && !ticks.resident.active);
            drawTick();assert(ticks.job.active);
            {CreakingFrame idle{&ticks};}
            assert(!ticks.job.active && !ticks.resident.active && !heartTracking);
            selected=old;d=savedData;heartDraw();assert(heartTracking && draws.empty());
        }
        style=saved;
        ray.direct=tree;frame.when=Clock::now();heartDraw();
        assert(markedHeart(client,region,heartPos));
        style.creakingLine=false;heartDraw();
        assert(draws.empty() && !heartTracking && !markedHeart(client,region,heartPos));
        style.creakingLine=true;ray.direct.reset();heartDraw();
        std::cout<<"PASS: "<<pairs<<" Creaking/villager geometry matches, both directions, heart outline ownership and transitions\n";
    }
    client.p.a.dim=1;heartDraw();assert(draws.empty());client.p.a.dim=0;
    client.p.a.alive=false;heartDraw();assert(draws.empty());client.p.a.alive=true;
    d={};peek::heart::send(d,{peek::heart::State::Linked,110});
    heartDraw();assert(draws.empty() && !heartTracking);
    d={};d.add(26,"@heart=109?");heartDraw();assert(draws.empty());
    std::cout<<"PASS: bidirectional ownership, missing heart, malformed ID, dead and cross-dimension actors\n";
    std::cout<<"PASS: Creaking pin at 9 projections, stale view and heart removal\n";
    std::cout<<"PASS: 96 HUD draws, first frame, rotated bed pairs, pixel-identical V1 and regular outlines, reloads, missing claim, clipping, stale camera and RGB isolation\n";
}
"""
if __name__ == '__main__':
    (build.BUILD/'village-render.cpp').write_text(code,encoding='utf8')
    build.toolchain()
    build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8','/I'+str(build.ROOT/'src'),'village-render.cpp','/Fe:village-render.exe')
    build.run(build.BUILD/'village-render.exe')
