// Replay the last visible interaction with value-only stand-ins for loaded blocks.
#include "../src/LastSeen.h"
#include <cassert>
#include <iostream>
enum class BlockActorType{Air,Chest,Hopper};
struct BlockPos {
    int x,y,z;
    bool operator==(BlockPos const&) const = default;
    BlockPos const& get()const{return *this;}
};
struct Block {
    BlockActorType mBlockEntityType;
    Block const& getBlockType()const{return *this;}
    BlockActorType getBlockEntityType()const{return mBlockEntityType;}
};
struct BlockActor {
    BlockPos pos;
    BlockActorType type;
    BlockPos const& getPosition()const{return pos;}
    BlockActorType getType()const{return type;}
};
struct ChestBlockActor:BlockActor{
    ChestBlockActor* mLargeChestPaired=nullptr;
    BlockPos mLargeChestPairedPosition{};
    bool mPairLead=false;
};
struct BlockSource {
    Block block[2];
    BlockActor const* current[2];
    bool loaded[2]{true,true};
    bool getChunkAt(BlockPos p)const{return p.x>=0 && p.x<2 && loaded[p.x];}
    Block const& getBlock(BlockPos p)const{assert(getChunkAt(p));return block[p.x];}
    BlockActor const* getBlockEntity(BlockPos p)const{assert(getChunkAt(p));return current[p.x];}
};
#include "../src/LiveContainer.h"
using namespace peek;
int main(){
    using enum BlockActorType;
    BlockPos a{0,72,540},b{1,72,540};
    ChestBlockActor left{{a,Chest}},right{{b,Chest}},replacement{{b,Chest}};
    left.mLargeChestPairedPosition=b;left.mPairLead=true;
    right.mLargeChestPairedPosition=a;
    BlockSource r{{{Chest},{Chest}},{&left,&right}};
    Target t{0,0,72,540},u{0,1,72,540};
    Preview pair{t,false,std::vector<Slot>(54)},solo{t,false,std::vector<Slot>(27)};
    pair.mate=u;
    auto far=pair;far.target=u;far.mate=t;
    auto ok=[&](Preview const& v){return liveSlots(r,v,r.block[v.target.x]);};
    for(int i=0;i<10000;++i){
        // Empty double chest freshly in view. Do not require an occupied slot.
        left.mLargeChestPaired=&right;right.mLargeChestPaired=&left;
        assert(ok(pair) && ok(far) && !ok(solo));
        assert(chestMate(r,t)==u && chestMate(r,u)==t);
        // Change identity, position and pairing during a single tick.
        r.loaded[1]=false;assert(!ok(pair) && !chestMate(r,t));r.loaded[1]=true;
        r.current[1]=nullptr;assert(!ok(pair));r.current[1]=&replacement;
        assert(!ok(pair));r.current[1]=&right;
        right.pos=a;assert(!ok(pair));right.pos=b;
        r.block[1].mBlockEntityType=Air;assert(!ok(pair));r.block[1].mBlockEntityType=Chest;
        right.mPairLead=true;assert(!ok(pair));right.mPairLead=false;
        right.mLargeChestPaired=nullptr;assert(!ok(pair) && !ok(solo));
        left.mLargeChestPaired=nullptr;assert(!ok(pair) && ok(solo));
        // A familiar block ID without a live actor is not a valid inventory.
        r.current[0]=nullptr;assert(!ok(solo));r.current[0]=&left;
        r.block[0].mBlockEntityType=Hopper;assert(!ok(solo));r.block[0].mBlockEntityType=Chest;
    }
    std::cout<<"PASS: 10000 first-view, pair split, stale snapshot, unload and replacement cycles\n";
}
