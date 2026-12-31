"""Exercise SpecialFocus against a sparse world. Use actual scan, path and crop code."""
from pathlib import Path
import sys, subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
build.toolchain()
out=build.BUILD/'focus-fixture'
out.mkdir(exist_ok=True)
src=build.ROOT/'src'
header=(src/'SpecialFocus.h').read_text('utf8')
code=r"""
#define PEEK_SIGNALS_TEST
#define PEEK_NATURE_TEST
#include "Presentation.h"
#include "Sight.h"
#include "Growth.h"
#include "ExtraSignals.h"
#include "ExtraNature.h"
#include "SignalLabels.h"
#include "AreaLedger.h"
#include "RedstoneGuide.h"
#include <map>
#include <cassert>
#include <iostream>
struct BlockPos{int x,y,z;auto operator<=>(BlockPos const&)const=default;};
struct Block{
 std::string id="air";int level{},dir=-1;bool powered=false;
 std::string_view getTypeName()const{return id;}
 bool isAir()const{return id=="air";}
};
struct BlockSource{
 std::map<BlockPos,Block> blocks;
 int reads=0;
 Block const& getBlock(BlockPos p){assert(p.x<16);++reads;return blocks[p];}
};
struct ActorRuntimeID{uint64_t rawID;};
struct Actor{
 bool hidden=false;int64_t uid=42;
 bool isInWorld(){return true;}bool isAlive(){return true;}bool hasUniqueID(){return true;}
 bool isInvisible(){return hidden;} int getDimensionId(){return 0;}
 ActorRuntimeID getRuntimeID(){return {12};}
 auto getOrCreateUniqueID(){struct ID{int64_t rawID;};return ID{uid};}
 int getVariant()const{return 0;} std::string_view getTypeName()const{return "minecraft:cow";}
};
struct Level{Actor mob;Actor* getRuntimeEntity(ActorRuntimeID r,bool){return r.rawID==12?&mob:nullptr;}};
struct MinecraftUIRenderContext{};
namespace peek {
std::optional<Target> chestMate(BlockSource&,Target){return {};}
namespace extra::natural {
bool inRange(BlockSource&,BlockPos p){return p.x<16;}
bool crop(std::string_view name){auto i=types::lookup(types::key(name));return i<types::count && types::cropPlant(types::all[i]);}
int value(Block const& b,std::string_view k){return k=="upper_block_bit"?0:b.level;}
}
namespace extra::circuitry {
bool loaded(BlockSource& r,BlockPos p){return natural::inRange(r,p);}
int prop(Block const& b,std::string_view k){return k=="toggle_bit"?int(b.powered):b.level;}
int hopperFacing(Block const& b){return b.dir;}
}
namespace village {struct Watch{static void show(auto&&...){}};}
namespace camera {
""" + header[header.index("struct SpecialFocus"):header.index("        if(!l.focus.locked")] + r"""
    }
};
}}
using namespace peek;
int main(){
    Layout l;Sight sight{};Level level;BlockSource r;camera::SpecialFocus f;
    MinecraftUIRenderContext ui;auto now=Clock::now();
    auto click=[&](){f.toggle(sight,level,r,l,[](auto const&){});};
    auto update=[&](int ms=500){now+=std::chrono::milliseconds(ms);f.draw(ui,sight,600,330,1,level,r,l,now);};
    assert(l.focus.visible(true) && !l.focus.visible(false));
    {
        camera::SpecialFocusLink link;
        struct Slot{uint64_t runtime;};
        struct People{int dim=0,count=1;Slot entries[1]={{42}};} people;
        Target one{0,2,64,2},two{0,3,64,2},other{0,5,64,2};
        sight.direct=one;assert(!link.pending(sight,f,now) && !link.active(0,f,people));
        f.target=one;f.mate=two;link.request(one,false,now);
        assert(link.active(0,f,people) && !link.active(1,f,people));
        assert(link.matches(two,one) && !link.matches(other,two));
        sight.direct=two;assert(link.pending(sight,f,now));
        assert(!link.pending(sight,f,now+std::chrono::seconds(3)));
        sight.direct=other;assert(!link.pending(sight,f,now));
        f={};assert(!link.active(0,f,people));
        link.request(forEntity(0,42),true,now);assert(link.active(0,f,people));
        people.count=0;assert(!link.active(0,f,people));
    }
    sight.direct=Target{0,0,64,0};
    r.blocks[{0,64,0}]={"stone"};
    camera::SurveySelection stats;
    auto surveyKey=[&](int bit=1){
        stats.validate(sight,r,l);
        return stats.press(bit,sight,r,l,{sight.dim,-3,64,7},[](auto const&){});
    };
    click();update();assert(f.target && !f.radius && !stats.target && !stats.firstCorner);
    click();l.focus.areaDrops=l.focus.areaItems=l.focus.areaMobs=false;
    click();assert(f.target);click();
    assert(surveyKey() && stats.target && !stats.opposite);
    assert(!surveyKey() && !stats.target);
    l.focus.areaDrops=l.focus.areaItems=l.focus.areaMobs=true;
    l.focus.areaCorners=true;
    r.blocks[{0,64,0}]={"hopper",0,0};
    click();update();assert(f.target && !stats.firstCorner && !stats.target);
    click();assert(!f.target && !stats.firstCorner);
    assert(!surveyKey() && stats.firstCorner);
    sight.direct=Target{0,9,64,1};r.blocks[{9,64,1}]={"stone"};
    assert(!surveyKey() && stats.firstCorner && !stats.target);
    sight.direct=Target{0,5,65,1};r.blocks[{5,65,1}]={"stone"};click();update();
    assert(f.target && stats.firstCorner && !stats.target);
    assert(surveyKey() && !stats.firstCorner && stats.opposite && stats.volume(l).size()=="6×2×2");
    auto footprint=stats.volume(l);
    click();assert(!f.target && stats.volume(l)==footprint);
    sight.direct=Target{0,0,64,0};click();update();assert(f.target && stats.volume(l)==footprint);
    sight.direct.reset();click();assert(!f.target && stats.volume(l)==footprint);
    assert(!surveyKey(2) && stats.shown==3);
    assert(!surveyKey() && stats.shown==2 && stats.target);
    assert(!surveyKey(2) && !stats.target);
    l.focus.areaCorners=false;
    // Special lock uses local wire data independently of hopper and survey options.
    sight.direct=Target{0,0,64,0};
    r.blocks.clear();
    r.blocks[{0,64,0}]={"minecraft:redstone_wire",14};
    r.blocks[{1,64,0}]={"minecraft:powered_repeater",2,4};
    r.blocks[{2,64,0}]={"redstone_wire",15};
    r.blocks[{3,64,0}]={"redstone_wire",14};
    l.focus.flow=false;l.focus.areaCorners=true;
    click();update();
    assert(f.target && f.circuit.nodes.size()==4 && !stats.firstCorner);
    assert(f.circuit.repeaters==1 && f.circuit.nodes[1].part.setting==2 && f.circuit.edges[0].arrow==1);
    assert(f.circuit.nodes[1].part.output==5 && f.circuit.edges[2].arrow==1);
    r.blocks[{1,64,0}]={"minecraft:unpowered_repeater",3,4};
    r.blocks[{2,64,0}]={"air"};update(160);
    assert(f.circuit.nodes.size()==2 && !f.circuit.nodes[1].part.signal);
    l.overlays.set(OverlayKind::Dust,1,false);update();
    assert(f.circuit.nodes.empty() && f.target);
    l.overlays.set(OverlayKind::Dust,1,true);click();
    sight.direct=Target{0,1,64,0};click();update();
    assert(f.circuit.nodes.size()==2 && f.circuit.nodes[0].part.setting==3);
    r.blocks[{1,64,0}]={"minecraft:powered_repeater",0,4};update();
    assert(f.target && f.circuit.nodes[0].part.setting==0);
    click();assert(!f.target && f.circuit.nodes.empty());
    l.focus.flow=true;l.focus.areaCorners=false;r.blocks.clear();
    // Only the wider scan reaches the unavailable chunk beginning at x=16.
    sight.direct=Target{0,12,64,0};
    r.blocks[{12,64,0}]={"wheat",2};
    r.blocks[{13,64,1}]={"wheat",7};
    r.blocks[{14,64,2}]={"carrots",7};
    r.blocks[{8,64,4}]={"wheat",7};
    r.blocks[{13,65,0}]={"wheat",7};
    click();sight.direct.reset();update();
    assert(f.field.total==3 && f.field.ready==2 && f.field.partial);
    auto reads=r.reads;update(15);assert(r.reads==reads+1);
    l.tools.farmRange=1;update();assert(f.field.total==2 && f.field.ready==1 && !f.field.partial);
    l.focus.sameCrop=false;update();assert(f.field.total==3 && f.field.ready==2);
    assert(f.cropFrames[0]==Preferences::WheatFrame && f.cropFrames[1]==Preferences::CarrotFrame);
    assert(Preferences::cropFrame("minecraft:beetroots")==Preferences::BeetFrame);
    assert(Preferences::cropFrame("torchflower")==Preferences::TorchFrame);
    assert(Preferences::cropFrame("pitcher_plant")==Preferences::PitcherFrame);
    r.blocks[{13,64,1}]={"wheat",0};update();assert(f.field.ready==1);
    r.blocks[{12,64,0}]={"air"};update(1);assert(!f.target);
    sight.direct=Target{0,12,63,0};r.blocks[{12,63,0}]={"farmland"};
    l.focus.sameCrop=true;click();update();assert(f.field.ready==1 && f.field.total==2);
    click();assert(!f.target);
    sight.direct=Target{0,0,64,0};
    r.blocks[{0,64,0}]={"hopper",0,4};r.blocks[{-1,64,0}]={"hopper",0,3};
    r.blocks[{-1,64,1}]={"hopper",0,0};r.blocks[{-1,63,1}]={"chest"};
    click();update();auto& marks=f.route.marks;
    assert(marks.size()==4 && marks[1].x==-1 && marks[2].z==1 && marks[3].y==63 && marks[3].rgb==0x7fff86);
    r.blocks[{0,63,0}]={"hopper",0,5};
    r.blocks[{1,63,0}]={"barrel"};update();
    assert(marks.size()==3 && marks[1].y==63 && f.branch.marks.size()==4 && f.branch.marks[1].x==-1);
    r.blocks[{0,63,0}].powered=true;update();
    assert(f.branch.marks.empty() && marks.size()==4 && marks[1].x==-1);
    r.blocks[{-1,64,0}]={"air"};
    r.blocks[{0,63,0}]={"hopper",0,5};
    r.blocks[{1,63,0}]={"chest"};
    update();assert(marks.size()==3 && marks[1].y==63 && marks[2].x==1 && marks[2].rgb==0x7fff86);
    r.blocks[{1,62,0}]={"hopper",0,0};r.blocks[{1,61,0}]={"chest"};
    update();assert(marks.size()==5 && marks[4].y==61);
    r.blocks[{0,63,0}].powered=true;update();assert(marks.size()==2 && marks[1].rgb==0xff903b);
    r.blocks[{0,63,0}]={"air"};update();assert(marks.size()==2 && marks[1].rgb==0xff5147);
    r.blocks[{-1,64,0}]={"hopper",0,5,true};update();
    assert(marks.size()==3 && marks[1].rgb==0xff903b && marks[2].rgb==0xff5147);
    sight.limit=6;sight.eye={-64,64.5,.5};update(1);assert(f.target);
    reads=r.reads;sight.eye={-1372.5,67.6,-2732.5};update(1);
    assert(r.reads==reads && !f.target && marks.empty() && f.labels[0].empty());
    sight.eye={0,65,0};click();update();
    l.focus.flow=false;update();assert(marks.empty() && f.target);
    sight.dim=1;update(1);assert(!f.target);
    sight={0,forEntity(0,12)};click();update();assert(f.target);
    level.mob.uid++;update(1);assert(!f.target);
    click();sight.direct.reset();click();assert(!f.target);
    l.focus.areaCorners=true;sight.dim=0;sight.limit=0;
    l.focus.special=false;
    assert(surveyKey() && stats.type=="@feet" && !stats.opposite && stats.target->x==-3);
    assert(!surveyKey() && !stats.target);
    sight.direct=Target{0,0,64,0};
    assert(!surveyKey(2) && stats.firstCorner);
    sight.direct.reset();assert(!surveyKey(2) && !stats.firstCorner && !stats.target);
    assert(surveyKey(2) && stats.type=="@feet" && stats.shown==2);
    sight.dim=1;stats.validate(sight,r,l);assert(!stats.target);
    std::cout<<"PASS: special lock, crops, range, unloaded chunks, path, loop, removal, dimension and actor reuse\n";
}
"""
(out/'focus.cpp').write_text(code,encoding='utf8')
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/MD','/EHsc','/utf-8','/I'+str(src),'focus.cpp','/Fe:focus.exe'],cwd=out,check=True)
subprocess.run([out/'focus.exe'],cwd=out,check=True)
