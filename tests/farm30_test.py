"""Replay real farm status rows, farm scans, bee harvesting and aging with a fixed tick clock."""
from pathlib import Path
import sys,subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
out=build.BUILD/'farm30'
out.mkdir(exist_ok=True)
src=build.ROOT/'src'
nature=(src/'ExtraNature.h').read_text('utf8')
code=r"""
#define PEEK_NATURE_TEST
#include "ExtraNature.h"
#include "Growth.h"
#include <map>
#include <cassert>
#include <iostream>
using namespace peek;
using namespace peek::extra;
using namespace peek::extra::natural;
struct BlockPos{int x,y,z;auto operator<=>(BlockPos const&)const=default;};
struct Vec3{float x=0,y=0,z=0;};
enum class ActorType{Mob};
struct UID{int64_t rawID;};
struct Actor{
    bool baby=false;Vec3 p;std::string id="minecraft:cow";int dim=0;
    bool mRemoved=false,hidden=false,alive=true;int64_t uid=15;
    bool hasUniqueID()const{return true;}
    UID getOrCreateUniqueID()const{return {uid};}
    bool isInWorld(){return true;}bool isPlayer(){return false;}bool isAlive(){return alive;}
    bool isInvisible(){return hidden;}bool hasType(ActorType){return true;}
    int getDimensionId(){return dim;}bool isBaby(){return baby;}
    auto getPosition(){return p;}std::string_view getTypeName(){return id;}
};
struct Level{
    struct Tick{uint64_t tickID=0;} tick;
    std::vector<Actor*> animals;int visits=0;
    auto getCurrentTick(){return tick;}
    auto& getRuntimeActorList(){++visits;return animals;}
};
struct Player{Level l;Level& getLevel(){return l;}};
enum class BlockActorType{Beehive};
struct BeehiveBlockActor{
    struct {std::array<int,3> bees{};auto const& get()const{return bees;}} mOccupants;
    BlockActorType getType(){return BlockActorType::Beehive;}
};
struct Block{
    std::string name="minecraft:air";int step=0;bool fertilizable=true;
    std::string_view getTypeName()const{return name;}
    auto& getBlockType()const{return *this;}
    bool canBeFertilized(auto&,BlockPos,Block const&)const{return fertilizable;}
};
struct Brightness{int mValue=0;Brightness const* operator->()const{return this;}};
struct BlockSource{
    Level level;int probes=0,reads=0;bool gap=false;
    BeehiveBlockActor hive;std::map<BlockPos,Block> cells;Block water{"water"};
    struct Light{Brightness sky{10},block{4};} light;
    Brightness mSkyDarken{2};
    auto getBrightnessPair(BlockPos){return light;}
    auto& getDimension(){return *this;}int getDimensionId(){return 0;}
    auto& getLevel(){return level;}
    auto getBlockEntity(BlockPos){return &hive;}
    int getMinHeight(){return -64;}int getMaxHeight(){return 320;}
    bool getChunkAt(BlockPos p){++probes;return !gap || p.x>=0;}
    auto& getBlock(BlockPos p){assert(!gap || p.x>=0);++reads;return cells[p];}
    auto& getLiquidBlock(BlockPos){return water;}
};
namespace peek::extra::natural {
    int value(Block const& b,std::string_view k){return k=="upper_block_bit"?0:b.step;}
""" + nature[nature.index("using std::to_string;\ninline std::string compactId"):nature.index("inline std::string itemName")] + nature[nature.index("inline bool inRange(BlockSource"):nature.index("inline void collect(Player& player,Target t")] + r"""
}
int main(){
    BlockSource r;BlockPos pos{0,64,0};
    auto has=[](ExtraData const& e,std::string text){
        return std::any_of(e.lines.begin(),e.lines.end(),[&](auto& line){return line.text.find(text)!=std::string::npos;});
    };
    for(auto id:{"bee_nest","beehive"})for(int i=-1;i<=6;++i)for(bool owner:{false,true}){
        r.cells[pos]={id,i};
        ExtraData e;garden(r,pos,e,bit(34),owner);
        assert(has(e,"可采收")==bool(i==5) && has(e,"烟熏后用空瓶或剪刀")==bool(i==5));
        assert(has(e,"巢内蜜蜂 3")==owner && has(e,"蜂蜜 ")==bool(i>=0 && i<=5));
    }
    r.cells[pos]={"wheat",6};r.cells[{0,63,0}]={"farmland",6};
    ExtraData grain;garden(r,pos,grain,bit(31)|bit(32)|bit(33),true);
    assert(has(grain,"阶段 6/7") && has(grain,"偏暗") && has(grain,"湿度 6/7") && has(grain,"可用骨粉"));
    // Live Bedrock 1.26.60 returns true even for wheat and carrots at 7/7.
    // Exercise feature 33 independently of the growth row, on both owners.
    for(bool owner:{false,true})for(auto flags:{bit(33),bit(31)|bit(33)}){
        auto check=[&](std::string id,int stage,bool native,bool allowed){
            r.cells[pos]={id,stage,native};
            ExtraData e;garden(r,pos,e,flags,owner);
            assert(has(e,"可用骨粉")==allowed && has(e,"当前不能用骨粉")==!allowed);
            if(!enabled(flags,31))assert(!has(e,"阶段 "));
        };
        for(auto id:{"wheat","minecraft:carrots","potatoes","beetroot"}){
            check(id,7,true,false);
            check(id,6,true,true);
            check(id,6,false,false);
            check(id,-1,true,true); // Unknown state falls back to the native check.
        }
        check("cocoa",2,true,false);
        check("cocoa",1,true,true);
        check("nether_wart",1,false,false);
        check("sapling",1,true,true);
        check("reeds",15,true,true);
        check("bamboo",0,false,false);
    }
    std::cout<<"PASS: 88 bone meal cases across maturity, missing data and native checks\n";
    r.cells[pos]={"bamboo"};r.cells[{0,65,0}]={"stone"};
    ExtraData cane;garden(r,pos,cane,bit(31),false);assert(has(cane,"上方受阻 stone"));
    for(bool owner:{false,true})for(auto flags:{bit(33),bit(31)|bit(33)}){
        for(auto id:{"reeds","sapling","bamboo","kelp"}){
            r.cells[pos]={id};
            r.cells[{0,65,0}]={"stone"};
            ExtraData blocked;garden(r,pos,blocked,flags,owner);
            assert(has(blocked,"上方受阻，骨粉可能无效") && !has(blocked,"可用骨粉"));
            r.cells[{0,65,0}]={"air"};
            ExtraData open;garden(r,pos,open,flags,owner);assert(has(open,"可用骨粉"));
        }
    }
    for(int x=-4;x<=4;++x)for(int z=-4;z<=4;++z)r.cells[{x,64,z}]={"wheat",7};
    clearNatureCaches();r.probes=0;
    auto field=survey(r,{0,63,0},false,true);
    assert(field.ready==81 && field.ripe==25 && !field.partial);
    int probes=r.probes,reads=r.reads;
    assert(survey(r,{0,63,0},false,true).ready==81 && r.reads==reads && r.probes==probes);
    r.gap=true;r.level.tick.tickID+=10;
    field=survey(r,{0,63,0},false,true);
    assert(field.partial && field.ready==45 && field.ripe==15);
    std::cout<<"PASS: 32 hive cases, growth, light, moisture, bone meal, blocked bamboo, 81 plants, "<<probes<<" chunk probes\n"<<std::flush;
    Player p;Actor child{true},adult{false,{8,0,0}},outside{false,{8.01f,0,0}},
        hidden{false},wrong{false},other{false};
    hidden.hidden=true;wrong.dim=1;other.id="minecraft:sheep";
    p.l.animals={&child,&adult,&outside,&hidden,&wrong,&other};
    auto census=[&](int tick){
        p.l.tick.tickID=tick;ExtraData e;herd(p,child,"cow",forEntity(0,23),e);return e;
    };
    assert(has(census(10),"成年 1 · 幼年 1"));
    assert(has(census(11),"成年 1 · 幼年 1") && p.l.visits==1);
    child.baby=false;auto result=census(12);
    assert(has(result,"已成年") && has(result,"成年 2 · 幼年 0"));
    assert(has(census(111),"已成年") && !has(census(112),"已成年"));
    child.baby=true;assert(has(census(113),"成年 1 · 幼年 1"));
    ++child.uid;child.baby=false;result=census(114);
    assert(!has(result,"已成年") && has(result,"成年 2 · 幼年 0"));
    p.l.animals.resize(1025,nullptr);
    assert(has(census(130),"局部"));
    clearNatureCaches();p.l.animals.clear();assert(has(census(131),"成年 0 · 幼年 0"));
    assert(probes==4);
    std::cout<<"PASS: 8m census, same-tick age update, alert expiry, actor reuse, cap and world transition\n";
}
"""
(out/'check.cpp').write_text(code,encoding='utf8')
build.toolchain()
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/O2','/utf-8','/I'+str(src),'check.cpp','/Fe:check.exe'],cwd=out,check=True)
subprocess.run([str(out/'check.exe')],cwd=out,check=True)
