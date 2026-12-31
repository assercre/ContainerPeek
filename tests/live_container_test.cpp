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
    BlockActorType type;
    Block const& getBlockType()const{return *this;}
    BlockActorType getBlockEntityType()const{return type;}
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
        assert(sameChestRead(r,t,&left,&right,u) && sameChestRead(r,u,&right,&left,t));
        assert(!sameChestRead(r,t,&left,&replacement,u));
        assert(!sameChestRead(r,t,&left,nullptr,{}));
        assert(chestMate(r,t)==u && chestMate(r,u)==t);
        // Change identity, position and pairing during a single tick.
        r.loaded[0]=false;assert(!ok(pair) && !ok(far) && !ok(solo));r.loaded[0]=true;
        r.loaded[1]=false;assert(!ok(pair) && !chestMate(r,t));r.loaded[1]=true;
        // Never follow an address obtained solely from stale pairing metadata.
        left.mLargeChestPaired=reinterpret_cast<ChestBlockActor*>(uintptr_t{1});
        assert(!ok(pair) && !chestMate(r,t));left.mLargeChestPaired=&right;
        r.current[1]=nullptr;assert(!ok(pair));r.current[1]=&replacement;
        assert(!sameChestRead(r,t,&left,&right,u));
        assert(!ok(pair));r.current[1]=&right;
        right.pos=a;assert(!ok(pair));right.pos=b;
        r.block[1].type=Air;assert(!ok(pair));r.block[1].type=Chest;
        right.mPairLead=true;assert(!ok(pair));right.mPairLead=false;
        right.mLargeChestPaired=nullptr;assert(!ok(pair) && !ok(solo));
        left.mLargeChestPaired=nullptr;assert(!ok(pair) && ok(solo));
        // A familiar block ID without a live actor is not a valid inventory.
        r.current[0]=nullptr;assert(!ok(solo));r.current[0]=&left;
        r.block[0].type=Hopper;assert(!ok(solo));r.block[0].type=Chest;
    }
    int guards=0,slots=0;
    for(int which=0;which!=5;++which)for(int broken=0;broken<=54;++broken){
        r.loaded[0]=r.loaded[1]=true;r.current[0]=&left;r.current[1]=&right;
        left.mLargeChestPaired=&right;right.mLargeChestPaired=&left;
        left.mPairLead=true;right.mPairLead=false;
        guards=slots=0;
        auto valid=[&]{
            ++guards;
            if(slots==broken){
                if(which==0)r.current[0]=nullptr;
                if(which==1)r.current[1]=&replacement;
                if(which==2)r.loaded[1]=false;
                if(which==3)left.mLargeChestPaired=nullptr;
                if(which==4){left.mPairLead=false;right.mPairLead=true;}
            }
            return sameChestRead(r,t,&left,&right,u,true);
        };
        bool complete=readChestRows(54,valid,[&](int index){
            assert(index==slots++);
            if(index+1==broken && broken%9)right.mLargeChestPaired=nullptr;
        },[](int){return false;});
        int stop=(broken==1 || broken==28)?broken:(broken+8)/9*9;
        assert(!complete && slots==stop && guards==slots/9+1+(slots>=1)+(slots>=28));
    }
    for(int n:{0,26,27,28,53,54,55}){
        slots=guards=0;
        bool complete=readChestRows(n,[&]{++guards;return true;},[&](int i){assert(i==slots++);},[](int){return false;});
        assert(complete==(n==27 || n==54));
        assert(slots==(complete?n:0) && guards==(complete?n/9+1+n/27:0));
    }
    int interrupted=0;
    for(int cycle=0;cycle<100;++cycle)for(int aimed:{0,1})for(int removed:{0,1})
    for(int stop:{0,27,53,4,8,26,33,49}){
        r.current[0]=&left;r.current[1]=&right;
        left.mLargeChestPaired=&right;right.mLargeChestPaired=&left;
        left.mPairLead=true;right.mPairLead=false;
        auto valid=[&]{return aimed?sameChestRead(r,u,&right,&left,t,false):sameChestRead(r,t,&left,&right,u,true);};
        int reads=0;
        auto nested=[&](int i){return i==stop && i!=0 && i!=27 && i!=53;};
        bool complete=readChestRows(54,valid,[&](int i){
            assert(i==reads++ && i<=stop);
            if(i==stop)r.current[removed]=nullptr;
        },nested);
        assert(!complete && reads==stop+1 && !ok(pair) && !ok(far));
        ++interrupted;
    }
    assert(interrupted==3200);
    std::cout<<"PASS: "<<interrupted<<" directed half-chest breaks at first access, last row and nested reads\n";
    std::cout<<"PASS: 10000 first-view, pair split, stale snapshot, unload and replacement cycles\n";
    std::cout<<"PASS: 275 row-copy interruptions including lead swap and final-row detach\n";
}
