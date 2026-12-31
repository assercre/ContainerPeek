"""Replay the real furnace and crafter previews against minimal actors."""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build

src=build.ROOT/'src'
signals=(src/'ExtraSignals.h').read_text(encoding='utf8')
code=r"""
#define PEEK_SIGNALS_TEST
#include "ExtraSignals.h"
#include "Preview.h"
#include <bitset>
#include <cassert>
#include <iostream>
#include <map>
using namespace peek;
enum class BlockActorType{Furnace,BlastFurnace,Smoker};
struct BlockPos{};
struct Item{std::string id;float ticks;bool accepted=true;};
struct Stack{
    Item const* mItem=nullptr;
    int mCount=0,mAuxValue=0;
    bool isNull()const{return !mItem || !mCount;}
    std::string getTypeName()const{return mItem->id;}
    int getMaxStackSize()const{return 64;}
    auto const& get()const{return *this;}
};
struct FurnaceBlockActor{
    BlockActorType type;
    int mBurnInterval=200,mLitTime=700,mCookingProgress=100,mLitDuration=1600;
    Stack mLastFuelItem;
    Stack slots[3]{};
    BlockActorType getType()const{return type;}
    int getContainerSize()const{return 3;}
    auto const& getItem(int i)const{return slots[i];}
    static bool isItemAllowedInFuelSlot(int i,Stack const& fuel,int n){
        return i==1 && fuel.mItem->accepted && n>0;
    }
    static float getItemBurnDuration(Item const& item,float){return item.ticks;}
};
struct BlockSource{
    FurnaceBlockActor f;
    auto getBlockEntity(BlockPos const&){return &f;}
};
auto inventory(FurnaceBlockActor const& f){return &f;}
namespace peek::extra::circuitry {
""" + signals[signals.index('inline void furnace(BlockSource'):signals.index('struct RecipeMemo')] + r"""
}
namespace recipe_fixture {
using namespace peek::extra::circuitry;
enum class BlockActorType{Crafter};
enum class Tag{Int,String};
struct Value{
    Tag type; int n;
    bool hold(Tag k)const{return k==type;}
    explicit operator int()const{return n;}
};
struct Compound{std::map<std::string,Value> mTags;};
struct Stack {
    std::string id;
    int mCount=0,aux=0;
    Compound const* mUserData=nullptr;
    bool isNull()const{return !mCount;}
    auto const& getTypeName()const{return id;}
    int getAuxValue()const{return aux;}
};
struct CraftingContainer {
    std::array<Stack,9> slots{};
    CraftingContainer(int w,int h){assert(w==3 && h==3);}
    void setItem(int i,Stack const& s){slots[i]=s;}
};
struct Level {
    int calls=0;
    uint64_t tickID=0;
    auto& getCurrentTick(){return *this;}
};
struct CrafterBlockActor {
    std::array<Stack,9> slots{};
    std::bitset<9> mask;
    std::bitset<9>* mDisabledSlots=&mask;
    auto getType()const{return BlockActorType::Crafter;}
    int getContainerSize()const{return 9;}
    auto const& getItem(int i)const{return slots[i];}
    static std::vector<Stack> getCraftableItem(CraftingContainer const& grid,Level& l){
        ++l.calls;
        if(grid.slots[0].id=="minecraft:iron_ingot" && grid.slots[8].mCount>=2)
            return {{"minecraft:bucket",1}};
        return {};
    }
};
struct BlockSource {
    CrafterBlockActor actor;
    Level l;
    auto getBlockEntity(BlockPos const&){return &actor;}
    auto& getLevel(){return l;}
};
auto inventory(CrafterBlockActor const& a){return &a;}
bool pendingLoot(CrafterBlockActor const&){return false;}
""" + signals[signals.index('struct RecipeMemo'):signals.index('#endif',signals.index('struct RecipeMemo'))] + r"""
void check(){
    extra::clearSignalCaches();
    BlockSource r;
    Target at{0,4,64,-2};
    auto& slots=r.actor.slots;
    auto sample=[&](uint64_t tick,int calls){
        ExtraData e;r.l.tickID=tick;
        crafter(r,{},at,e);
        assert(r.l.calls==calls);
        std::string all;
        for(auto& row:e.lines){assert(row.id==16);all+=row.text+'\n';}
        return all;
    };
    std::string positive="配方 bucket\n预计可合成 3\n";
    std::string missing="上次配方 bucket\n缺少 iron_ingot ×1\n";
    assert(sample(0,0)=="暂无材料\n");
    slots[0]=slots[8]={"minecraft:iron_ingot",3};
    for(int i=1;i<=60;++i)assert(sample(i,1)==positive);
    assert(sample(61,2)==positive);
    slots[8].mCount=1;
    for(int i=62;i<72;++i)assert(sample(i,3).starts_with("没有匹配配方"));
    assert(sample(72,4).starts_with("没有匹配配方"));
    slots[8].mCount=3;
    assert(sample(73,5)==positive);
    slots[8]={};
    assert(sample(74,6)==missing && sample(83,6)==missing && sample(84,7)==missing);
    slots[0]={};
    assert(sample(85,7)=="上次配方 bucket\n缺少 iron_ingot ×2\n");
    assert(sample(1273,7).starts_with("上次配方") && sample(1274,7)=="暂无材料\n");
    slots[0]=slots[8]={"minecraft:iron_ingot",3};
    assert(sample(1275,8)==positive);
    slots[8].aux=1;assert(sample(1276,9)==positive);
    r.actor.mask.set(3);assert(sample(1277,10)==positive);
    slots[0].id="minecraft:gold_ingot";assert(sample(1278,11).starts_with("没有匹配配方"));
    Compound custom;
    custom.mTags["display"]={Tag::String,0};
    slots[0].mUserData=&custom;
    assert(sample(1279,12).starts_with("没有匹配配方") && sample(1280,13).starts_with("没有匹配配方"));
    slots[0].id="minecraft:iron_ingot";
    assert(sample(1281,14)==positive && sample(1282,15)==positive);
    slots[0].mUserData=nullptr;
    assert(sample(1283,16)==positive && sample(1285,16)==positive);
    assert(sample(1284,17)==positive);
    ++at.dim;assert(sample(1285,18)==positive);
    extra::clearSignalCaches();assert(sample(1286,19)==positive);
    Compound data;
    slots[0].mUserData=&data;
    assert(sample(1287,20)==positive && sample(1288,20)==positive);
    data.mTags["Damage"]={Tag::Int,0};
    assert(sample(1289,21)==positive && sample(1290,21)==positive);
    data.mTags["Damage"].n=2;
    assert(sample(1291,22)==positive);
    slots[0].id="minecraft:diamond_sword";
    for(int i=1292;i<1302;++i)assert(sample(i,23).starts_with("没有匹配配方"));
    sample(1302,24);
    data.mTags["Damage"].type=Tag::String;
    sample(1303,25);sample(1304,26);
    data.mTags["Damage"].type=Tag::Int;
    data.mTags["display"]={Tag::String,0};
    sample(1305,27);sample(1306,28);
    std::cout<<"PASS: 60/10 tick crafter hit/miss limits, exact slots, tags, history, dimension, rewind and reset\n";
}
}
int main(){
    recipe_fixture::check();
    using namespace peek::extra::circuitry;
    Item coal{"minecraft:coal",0},input{"minecraft:raw_iron",0},out{"minecraft:iron_ingot",0};
    Item wood{"minecraft:oak_planks",300},custom{"example:coal",0},bucket{"minecraft:bucket",0,false};
    BlockSource region{};
    auto& f=region.f;
    auto lines=[&]{
        ExtraData e;furnace(region,{},e);
        std::string all;
        for(auto& row:e.lines){assert(row.id==17);all+=row.text+'\n';}
        return all;
    };
    for(auto type:{BlockActorType::Furnace,BlockActorType::BlastFurnace,BlockActorType::Smoker}){
        f.type=type;int interval=f.mBurnInterval=type==BlockActorType::Furnace?200:100;
        f.mLitDuration=interval*8;f.mLitTime=interval*4-20;f.mCookingProgress=20;
        f.slots[0]={&input,36};f.slots[1]={&coal,7};f.slots[2]={&out,4};
        f.mLastFuelItem={};
        std::string finish="预计烧完 "+std::to_string((36*interval-20)/20)+"s\n";
        for(float invalid:{0.f,-1.f,INFINITY,NAN}){
            coal.ticks=invalid;
            assert(lines()=="燃料可烧约 60\n"+finish);
        }
        f.mLastFuelItem={&coal,0};
        assert(lines()=="燃料可烧约 60\n"+finish);
        f.slots[1]={&coal,2};
        assert(lines()=="燃料可烧约 20\n燃料不足 · 缺口 16 件\n");
        f.slots[1]={};assert(lines()=="燃料可烧约 4\n燃料不足 · 缺口 32 件\n");
        f.slots[1]={&bucket,1};assert(lines()=="燃料可烧约 4\n燃料不足 · 缺口 32 件\n");
        f.slots[1]={&custom,9};assert(lines()=="余火可烧 4\n未同步\n");
        f.slots[2].mCount=64;assert(lines()=="余火可烧 4\n成品已满\n");
    }
    f={};f.mLastFuelItem={&coal,1};f.slots[0]={&input,36};
    f.slots[1]={&wood,2};
    assert(lines()=="燃料可烧约 7\n燃料不足 · 缺口 29 件\n");
    f.slots[1]={&custom,2};f.mLastFuelItem={&custom,1};f.mLitDuration=900;
    assert(lines()=="燃料可烧约 13\n燃料不足 · 缺口 23 件\n");
    f.mLastFuelItem.mAuxValue=1;
    assert(lines()=="余火可烧 4\n未同步\n");
    assert(fuelDuration("minecraft:charcoal",100,0,0)==800);
    assert(fuelDuration("coal_block",200,0,0)==16000);
    assert(fuelDuration("custom:coal",200,0,0)<0);
    assert(fuelDuration("minecraft:coal",200,0,1234)==1234);
    std::cout<<"PASS: coal reserve after four smelts, 3 furnace types, missing duration, fuel change, unknown, bucket, full output and shortage\n";
}
"""
build.toolchain()
with tempfile.TemporaryDirectory(prefix="furnace-",dir=build.BUILD) as tmp:
    out=Path(tmp)
    (out/'check.cpp').write_text(code,encoding='utf8')
    subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/O2','/utf-8','/I'+str(src),'check.cpp','/Fe:check.exe'],cwd=out,check=True)
    subprocess.run([str(out/'check.exe')],cwd=out,check=True)
