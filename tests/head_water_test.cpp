#include "../src/WaterClock.h"
#include <cassert>
#include <string>
#include <iostream>

struct BlockPos{int x,y,z;};
struct Pos{float x,y,z;};
struct Mob{Pos eyes; Pos getEyePos()const{return eyes;} Pos getHeadPos()const{return {0,66,0};}};
struct Old{Pos getHeadPos()const{return {-.1f,64.8f,-.5f};}};
struct Block{
    std::string_view name="minecraft:air",half="";
    int top=-1,depth=-1;
    auto getTypeName()const{return name;}
};
auto blockStates(Block const& b){return &b;}
auto tagText(Block const& b,std::string_view key,int){return key=="minecraft:vertical_half"?b.half:std::string_view{};}
int tagNumber(Block const& b,std::string_view key,int){return key=="liquid_depth"?b.depth:b.top;}
struct World{
    Block at{},liquid{},above{"minecraft:water"};
    bool loaded=true;
    int visits=0;
    int getMinHeight(){return -64;}
    int getMaxHeight(){return 320;}
    bool getChunkAt(BlockPos){return loaded;}
    Block const& getBlock(BlockPos p){++visits;assert(p.x==-1 && p.z==-1);return p.y==64?at:above;}
    Block const& getLiquidBlock(BlockPos p){++visits;assert(p.y==64);return liquid;}
};
#include "../src/HeadWater.h"
int main(){
    using namespace peek;
    using namespace peek::village;
    World w;
    Mob adult{{-.1f,64.8f,-.5f}},small{{-.1f,64.2f,-.5f}};
    // Dry head, ceiling slab, water above it. Never sample above the eyes.
    w.above={"minecraft:oak_slab","top"};
    assert(!wetHead(adult,w) && !wetHead(small,w));
    w.above={"minecraft:water"};
    assert(!wetHead(adult,w) && !wetHead(Old{},w));
    w.at={"minecraft:oak_slab","top"};
    assert(!wetHead(adult,w) && !wetHead(small,w));
    w.liquid={"minecraft:water"};
    assert(!wetHead(adult,w) && wetHead(small,w));
    w.at={"stone_block_slab2","",0};
    assert(wetHead(adult,w) && !wetHead(small,w));
    for(auto id:{"double_stone_block_slab2","oak_double_slab","minecraft:double_wooden_slab","oak_slab"}){
        w.at={id};
        assert(!wetHead(adult,w) && !wetHead(small,w));
    }
    Mob boundary{{-.1f,64.5f,-.5f}};
    w.at={"stone_block_slab4","",1};
    assert(wetHead(small,w) && !wetHead(boundary,w));
    w.at={"minecraft:oak_slab","bottom"};
    assert(!wetHead(small,w) && wetHead(boundary,w));
    w.liquid={"flowing_water","",-1,6};
    assert(!wetHead(adult,w));
    w.at={"minecraft:kelp"};
    assert(!wetHead(adult,w) && wetHead(small,w));
    w.at={"minecraft:flowing_water","",-1,7};
    assert(!wetHead(small,w) && wetHead(Mob{{-.1f,64.1f,-.5f}},w));
    w.at={"minecraft:flowing_water","",-1,8};
    assert(wetHead(adult,w) && wetHead(small,w));
    w.liquid={"minecraft:water"};
    w.at={"minecraft:kelp"};
    assert(wetHead(adult,w));
    w.liquid={};
    for(auto id:{"minecraft:water","flowing_water","bubble_column"}){
        w.at={id}; assert(wetHead(adult,w) && wetHead(small,w) && wetHead(Old{},w));
    }
    int reads=w.visits;
    w.loaded=false;
    assert(!wetHead(adult,w));
    w.loaded=true;
    assert(!wetHead(Mob{{-.1f,320.f,-.5f}},w) && !wetHead(Mob{{NAN,64.f,-.5f}},w));
    assert(reads==w.visits);
    for(auto state:{State::DrownWait,State::HuskWait}){
        auto t=forEntity(0,94);
        WaterClock clock;
        Info soak{state};
        assert(soaking(state) && clock.sample(t,100,soak)->seconds==30);
        assert(clock.sample(t,140,soak)->seconds==28);
        clock.cancel(t);
        assert(clock.sample(t,141,soak)->seconds==30);
    }
    assert(!soaking(State::Drowning) && !soaking(State::ToZombie));
    std::cout<<"Head water, dry slab, water layers and timer reset OK\n";
}
