"""Compile the actual HSA collector and HUD with an offline world and UI recorder.
This fixture neither starts Bedrock nor opens a window or socket.
"""
from pathlib import Path
import subprocess, sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
import build
build.toolchain()
out=build.BUILD/'hsa-fixture'
out.mkdir(exist_ok=True)
def body(name):
    s=(root/'src'/name).read_text(encoding='utf8')
    return s[s.index('namespace peek::hsa {'):]
code=r'''
#include "HsaMap.h"
#include "ToggleKey.h"
#include "HsaHoldDiagnostics.h"
#include "Localize.h"
#include <atomic>
#include <cassert>
#include <mutex>
#include <iostream>
#include <memory>
#include <map>
#include <climits>
using namespace peek;
using namespace peek::hsa;
struct BlockPos {int x,y,z;};
struct ChunkPos {int x,z;};
struct BoundingBox {BlockPos min,max;};
enum class ChunkState {Loaded,Generating};
enum class HardcodedSpawnAreaType {WitchHut,NetherFortress,PillagerOutpost,OceanMonument,None};
namespace br {using ChunkEntity=int;}
template<class T>struct Field {
    T value;
    T const& get()const{return value;}
    T const* operator->()const{return &value;}
};
template<class T>struct Pool : std::map<int,T> {
    T const& get(int i)const{return this->at(i);}
    auto const& each()const{return *this;}
};
struct Name {Field<std::string> type;};
struct Bounds {Field<BoundingBox> box;};
struct Parent {int id;};
struct FullStructureBoundingBox {};
struct Registry {Field<std::tuple<Pool<Name>,Pool<Bounds>,Pool<Parent>,Pool<FullStructureBoundingBox>>> mData;};
struct Structure {Field<std::string> mKey;};
struct Instance {Structure* mStructure;Field<BoundingBox> mBox;};
struct Volume {
    Field<Registry> mDataRegistry;
    Field<std::vector<Instance*>> mStructureReferences,mStructures;
    std::vector<BlockPos> spawns;
    mutable int calls=0;
    auto structureSpawnPos()const{++calls;return spawns;}
};
struct Legacy {HardcodedSpawnAreaType type;Field<BoundingBox> aabb;};
struct LevelChunk {
    Field<Volume> mLevelChunkVolumeData;
    Field<std::atomic<ChunkState>> mLoadState;
    Field<std::vector<Legacy>> mSpawningAreas;
};
struct World {
    int reads=0;
    std::map<std::pair<int,int>,LevelChunk> chunk;
    LevelChunk* getChunk(ChunkPos pos){
        ++reads;
        auto it=chunk.find({pos.x,pos.z});return it==chunk.end()?nullptr:&it->second;
    }
};
struct ActorUniqueID {int64_t rawID;};
struct Player {
    World& world; BlockPos body{-1,62,-16};bool mIsHostingPlayer=true;int dimension=0;
    int getDimensionId()const{return dimension;}
    auto getPosition()const{return body;}
    auto& getDimensionBlockSource(){return world;}
    ActorUniqueID getOrCreateUniqueID(){return {42};}
    bool isAlive(){return true;}
};
struct Level {
    Player& p;
    Player* getPlayer(ActorUniqueID id){return id.rawID==42?&p:nullptr;}
    void forEachPlayer(auto fn){fn(p);}
};
namespace peek::script {
constexpr char interest[]="interest";
std::string sent,response;
void sendInterest(std::string s){sent=s;}
void send(Player&,char const*,std::string s){response=s;}
}
struct Vec3 {float x,y,z;};
#include "OverlaySight.h"
struct MinecraftUIRenderContext {};
namespace peek::village {struct Watch{
    static inline std::array<std::string,5> lines;
    static inline int used=0;
    static void show(MinecraftUIRenderContext&,float,float,std::array<std::string,5> const& rows,int count,int,std::array<float,4>* bounds){
        assert(count>=1 && count<=5);lines=rows;used=count;
        if(bounds)*bounds={5,139,38,42.f+14.f*count};
    }
};}
namespace peek::camera {
struct VillageBatch {
    static constexpr unsigned capacity=748;
    static inline bool ready=true;
    static inline int batches=0;
    VillageBatch(MinecraftUIRenderContext&,unsigned){++batches;}
    bool usable()const{return ready;}
};
std::vector<unsigned> inks;
struct Shape {Vec3 a,b;};
std::vector<Shape> edges,boxes;
struct Canvas {
    VillageBatch* batch=nullptr;
    Vec3 eye{};
    float w=640,h=360,focal=1,pixel=.5;
    bool lightFrames=false;
    struct {
        Vec3 forward{0,0,-1},right{1,0,0},up{0,1,0};
        unsigned count=0;
        void segment(Vec3 a,Vec3 b,float){edges.push_back({a,b});}
        void box(Vec3 a,Vec3 b,float,float=32){boxes.push_back({a,b});}
    } mesh;
    void submit(unsigned tint,unsigned){inks.push_back(tint);}
    void flush(){}
};
Canvas focusCanvas(MinecraftUIRenderContext&,Sight const&,float,float,float){return {};}
}
''' +body('HsaRead.h') + body('HsaPanel.h') + r'''
int main(){
    using Watch=peek::village::Watch;
    World world;Player p{world};Level level{p};MinecraftUIRenderContext ui;
    auto& c=world.chunk[{-1,-1}];auto& v=c.mLevelChunkVolumeData.value;
    c.mLoadState.value=ChunkState::Loaded;
    auto& loading=world.chunk[{-1,-2}];loading.mLoadState.value=ChunkState::Generating;
    auto& pool=v.mDataRegistry.value.mData.value;
    std::get<0>(pool)[1].type.value="minecraft:swamp_hut";
    std::get<1>(pool)[1].box.value={{-15,60,-14},{-10,74,-10}};
    std::get<0>(pool)[2].type.value="pillager_outpost";
    std::get<1>(pool)[3].box.value={{-10,60,-8},{-9,84,-5}};
    std::get<2>(pool)[3].id=2;
    // An outpost's full-height registry record is not a second spawn piece.
    std::get<2>(pool)[5].id=2;
    std::get<1>(pool)[5].box.value={{-10,60,-8},{-9,319,-5}};
    std::get<3>(pool)[5]=FullStructureBoundingBox{};
    Structure monument{{"ocean_monument"}};
    Instance parent{&monument,{{{-3,50,-4},{24,85,22}}}};
    v.mStructureReferences.value={&parent};
    std::get<1>(pool)[4].box.value={{-3,51,-4},{-1,62,-1}};
    c.mSpawningAreas.value={{HardcodedSpawnAreaType::NetherFortress,{{{-15,90,-14},{-10,97,-10}}}}};
    v.spawns={{-14,62,-13},{-14,62,-13},{-9,81,-6},{-1,55,-1},{-14,92,-13},{-5,65,-7}};
    Center body{0,-1,-1};Request q{32,2,true};
    auto data=collect(p,body,q);
    assert(data.partial && world.reads==25 && v.calls==1 && !loading.mLevelChunkVolumeData.value.calls);
    assert(data.points.size()==5 && data.points[0].count==2 && data.boxes.size()==4);
    for(int i=0;i<5;++i)assert(data.points[i].kind==Kind((i+1)%5));
    Level other{p}; TickSamples tick;Lease a,b;
    auto now=Clock::now();a.update(q.wire(),now);b.update("H 42 2 1",now);
    tick.send(p,a,now);assert(Snapshot::unpack(script::response,q,body)==data);
    tick.send(p,b,now);assert(world.reads==50 && Snapshot::unpack(script::response,{42,2,true},body)==data);
    tick.send(p,a,now+500ms);assert(world.reads==50);
    std::cout<<"PASS: loaded chunks only, 4 structure sources, unknown, per-tick shared sample and isolated request serials\n";
    Panel overlay;Layout l;l.focus.hsa=true;l.focus.hsaBounds=true;
    auto sight=sightLine(0,{}, {-13.5,62.5,-15.5},{0,0,1},6);
    std::array<float,4> card{};
    auto draw=[&](bool detail=false,unsigned down=0,int offset=0,float h=360){
        camera::edges.clear();camera::boxes.clear();camera::inks.clear();Watch::used=0;
        bool used=overlay.frame(ui,p,sight,l,640,h,.5f,Clock::now(),offset,detail,down,&card);
        assert(card[3]==(Watch::used?42.f+14.f*Watch::used:0.f));
        return used;
    };
    overlay.local(level);assert(world.reads==50);
    draw();overlay.local(level);draw();
    assert(Watch::used==4 && Watch::lines[1].find("女巫小屋")!=std::string::npos &&
           Watch::lines[1].find("×2")!=std::string::npos && Watch::lines[2]=="女巫");
    assert(Watch::lines[3]=="-15  60  -14  →  -10  74  -10");
    assert(camera::boxes.size()==9 && camera::edges.size()==5);
    for(auto const& point:data.points)assert(std::any_of(camera::edges.begin(),camera::edges.end(),[&](auto edge){
        return edge.a.x==point.at.x && edge.a.z==point.at.z && edge.a.y==column(point,data.boxes).lo.y &&
               edge.b.x==point.at.x && edge.b.z==point.at.z && edge.b.y==point.at.y+1;
    }));
    assert(std::any_of(camera::boxes.begin(),camera::boxes.end(),[](auto outline){
        return outline.a.x==-15 && outline.b.x==-9 && outline.b.y==75 && outline.b.z==-9;
    }));
    assert(camera::inks.back()==0xfff492);
    l.focus.hsaBounds=false;draw();
    assert(camera::boxes.size()==5 && camera::edges.size()==5 && overlay.query.boxes);
    assert(std::any_of(camera::edges.begin(),camera::edges.end(),[](auto edge){
        return edge.a.y==61 && edge.b.y==82;
    }));
    l.focus.hsaBounds=true;
    draw(true);assert(Watch::used==4 && Watch::lines[0].ends_with("1/2"));
    // Hold left Alt across many render frames. Repeated key-down events
    // during an OS auto-repeat must not skip additional pages.
    for(int fps:{20,60,144,360}){
        InspectChords keys;
        keys.bind(164,{82,33,34,36});
        HoldDiagnostics tracker;
        unsigned flags=0;
        auto log=[&](unsigned n,char const*){assert(n>=180 && n<=183);flags|=1u<<(n-180);};
        bool alt=false,up=false,dn=false;
        auto held=[&](int key){return (key==164 && alt)||(key==33 && up)||(key==34 && dn);};
        for(int i=0;i<=4*fps;++i){
            alt=i<4*fps;
            if(i==0 || !alt)keys.observe(164,alt,true,held);
            bool prev=up,next=dn;
            dn=i>=2*fps && i<2*fps+fps/2;
            up=i>=3*fps && i<3*fps+fps/2;
            if(prev||up)keys.observe(33,up,true,held);
            if(next||dn)keys.observe(34,dn,true,held);
            unsigned edge=keys.take(alt,held)&6;
            assert(edge==(i==2*fps?4u:i==3*fps?2u:0u));
            bool list=draw(alt||edge,edge);
            tracker.observe(now+std::chrono::milliseconds(i*1000/fps),overlay,alt,list,card[1]>card[0],edge,log);
            assert(overlay.page==(i>=2*fps && i<3*fps?1:0));
            if(alt)assert(Watch::lines[0].ends_with(overlay.page?"2/2":"1/2"));
            else assert(!list && overlay.previousPage==-1 && Watch::lines[2]=="女巫");
        }
        assert(flags==15);
    }
    std::cout<<"PASS: left Alt four-second input replay at 20/60/144/360 FPS, repeat suppression, next, previous and summary\n";
    draw(true,4);assert(Watch::used==3 && Watch::lines[0].ends_with("2/2"));
    draw(true,2);assert(Watch::lines[0].ends_with("1/2"));
    assert(draw(true,4,2,120) && Watch::used==2 && Watch::lines[0].ends_with("2/5"));
    assert(!draw(true,4,2,119) && !Watch::used && overlay.page==1);
    assert(!draw(true,4,-1) && overlay.page==1);
    assert(draw(true) && Watch::used==4 && Watch::lines[0].ends_with("1/2"));
    draw(false,0,-1);assert(!Watch::used && camera::boxes.size()==9);
    l.focus.hsaCorner=false;l.focus.hsaHut=false;draw();assert(camera::edges.empty() && camera::boxes.size()==7);
    l.focus.hsaInfo=false;draw();assert(!Watch::used);
    camera::VillageBatch::ready=false;draw();assert(camera::boxes.size()==1);camera::VillageBatch::ready=true;
    for(int i=0;i<5000;++i)draw();
    assert(world.reads==75);
    std::cout<<"PASS: HSA reservation follows visible detail rows, suppressed panel and HUD-only markers\n";
    std::cout<<"PASS: correct edges, inclusive coordinates, marker counts, list pages, filters, fallback, no world reads during render\n";
    overlay.clear(true);overlay.receive("?s");l.focus.hsaInfo=true;l.focus.hsaHut=true;
    draw();auto req=Request::parse(script::sent);assert(req && req->radius==2 && req->boxes && !req->extended);
    overlay.receive("?s2");draw();req=Request::parse(script::sent);assert(req && req->extended);
    overlay.receive(data.pack(req->serial));draw();assert(Watch::used==4);
    auto initial=data;
    initial.addPoint({-40,65,-4},Kind::Hut);
    initial.addBox({{-47,60,-9},{-35,74,-1},Kind::Hut});
    overlay.receive(initial.pack(req->serial));draw();assert(camera::boxes.size()==11);
    auto stamp=overlay.arrived;
    p.body.x=1;draw();assert(camera::boxes.size()==9 && overlay.carried && overlay.latest->partial);
    assert(!overlay.latest->points.empty() && overlay.arrived==stamp && script::sent==req->wire());
    overlay.receive(initial.pack(req->serial));draw();assert(camera::boxes.size()==9 && overlay.arrived==stamp);
    overlay.arrived-=1900ms;draw();assert(camera::boxes.empty());
    overlay.nextSend={};draw();
    auto adjacent=Request::parse(script::sent);assert(adjacent && adjacent->serial!=req->serial);
    Snapshot fresh{{0,0,-1}};
    overlay.receive(fresh.pack(adjacent->serial));draw();assert(camera::boxes.empty() && !overlay.carried);
    fresh.addPoint({1,60,-8},Kind::Outpost);overlay.receive(fresh.pack(adjacent->serial));
    assert(!draw(true,4) && camera::boxes.size()==1);
    p.body.x=33;draw();assert(camera::boxes.empty() && !overlay.latest);
    p.body.x=1;draw();overlay.receive(fresh.pack(overlay.query.serial));draw();assert(camera::boxes.size()==1);
    p.dimension=1;sight.dim=1;draw();assert(camera::boxes.empty());
    p.dimension=0;sight.dim=0;p.body.x=-1;l.focus.hsaNear=true;draw();
    req=Request::parse(script::sent);assert(req && req->radius==1);
    overlay.receive(data.pack(req->serial));draw();assert(!camera::boxes.empty());
    overlay.arrived-=4s;draw();assert(camera::boxes.empty());
    overlay.disable();assert(script::sent=="H 0" && !overlay.active);
    overlay.receive(data.pack(req->serial));assert(!overlay.latest);
    overlay.clear(true);assert(!overlay.extended);draw();overlay.local(level);draw();assert(world.reads==84 && !camera::boxes.empty());
    std::cout<<"PASS: negotiated stream, stale packet, dimension/chunk transitions, stale timer, 3x3 on reconnect\n";
    {
        world.reads=0;
        Player neighbor{world};neighbor.body.x=0;
        Player remote{world};remote.dimension=1;
        TickSamples service;
        auto ask=[&](Player& player,Request request){
            Lease lease;lease.update(request.wire(),now);
            service.send(player,lease,now);
            auto r=Snapshot::unpack(script::response,request,*playerCenter(player));assert(r);
            return *r;
        };
        assert(ask(p,q)==data && world.reads==25);
        auto near=ask(neighbor,{7,2,true});
        assert(near.points==data.points && near.boxes==data.boxes && world.reads==30);
        assert(ask(neighbor,{8,1,true}).points==data.points && world.reads==30);
        assert(ask(p,{9,1,false}).boxes.empty() && world.reads==39);
        assert(ask(remote,q).origin.dim==1 && world.reads==64);
        World empty;Player stranger{empty};
        assert(ask(stranger,q).points.empty() && empty.reads==25);
        service={};assert(ask(p,q)==data && world.reads==89);
        std::cout<<"PASS: adjacent 5x5 requests take 30 chunk reads, radius reuse and separate sources, dimensions, ticks, bounds\n";
    }
}
'''
(out/'hsa-panel.cpp').write_text(code,encoding='utf8')
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/O2','/utf-8','/I'+str(root/'src'),'/I'+str(next((build.BUILD/'headers').glob('json-*/json-*/single_include'))),'hsa-panel.cpp','/Fe:hsa-panel.exe'],cwd=out,check=True)
subprocess.run([str(out/'hsa-panel.exe')],cwd=out,check=True)
