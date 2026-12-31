#pragma once
// Only borrow actors from the current, loaded region on the calling thread.
// A cached pair address is an identity check, never a source to dereference.
namespace peek {
inline BlockActor const* loadedActor(BlockSource const& region,BlockPos const& pos,Block const& block){
    auto a=region.getBlockEntity(pos);
    if(!a || a->getPosition()!=pos || a->getType()!=block.getBlockType().getBlockEntityType())return nullptr;
    return a;
}
inline BlockActor const* liveActor(BlockSource const& region,BlockPos const& pos,Block const& block){
    if(!region.getChunkAt(pos))return nullptr;
    return loadedActor(region,pos,block);
}
inline BlockActor const* liveActor(BlockSource const& region,BlockPos const& pos){
    if(!region.getChunkAt(pos))return nullptr;
    return loadedActor(region,pos,region.getBlock(pos));
}
inline ChestBlockActor const* livePartner(BlockSource const& region,ChestBlockActor const& first){
    ChestBlockActor const* expected=first.mLargeChestPaired;
    if(!expected)return nullptr;
    auto here=first.getPosition();
    bool lead=first.mPairLead;
    auto other=first.mLargeChestPairedPosition.get();
    if(!pairDirection({0,here.x,here.y,here.z},{0,other.x,other.y,other.z}))return nullptr;
    auto b=liveActor(region,other);
    if(!b || b!=expected || b->getType()!=BlockActorType::Chest)return nullptr;
    auto pair=static_cast<ChestBlockActor const*>(b);
    if(pair->mLargeChestPaired!=&first || pair->mLargeChestPairedPosition.get()!=here ||
       lead==bool(pair->mPairLead))return nullptr;
    return pair;
}
inline std::optional<Target> chestMate(BlockSource const& region,Target t) {
    auto a=liveActor(region,{t.x,t.y,t.z});
    if(!a || a->getType()!=BlockActorType::Chest)return {};
    auto pair=livePartner(region,static_cast<ChestBlockActor const&>(*a));
    if(!pair)return {};
    auto const& pos=pair->getPosition();
    return Target{t.dim,pos.x,pos.y,pos.z};
}
// Invoked on the owning tick thread. Compare identity against the live region
// *before* touching either half again. A replacement may reuse the same block ID.
inline bool sameChestRead(BlockSource const& region,Target target,BlockActor const* selected,
                          BlockActor const* partner,std::optional<Target> mate,std::optional<bool> lead={}){
    auto current=liveActor(region,{target.x,target.y,target.z});
    if(!current || current!=selected || current->getType()!=BlockActorType::Chest)return false;
    auto const& chest=static_cast<ChestBlockActor const&>(*current);
    if(!mate)return !partner && !chest.mLargeChestPaired;
    if(!partner || !pairDirection(target,*mate) || (lead && *lead!=bool(chest.mPairLead)))return false;
    auto actual=livePartner(region,chest);
    if(!actual || actual!=partner)return false;
    auto const& pos=actual->getPosition();
    return mate->x==pos.x && mate->y==pos.y && mate->z==pos.z;
}
// Every row starts with a fresh ownership check. A detach while copying the
// final row must discard the draft as well. Never publish a partial grid.
template<class Validate,class Copy,class Resolved>
inline bool readChestRows(int count,Validate&& valid,Copy&& copy,Resolved&& resolved){
    if(count!=27 && count!=54)return false;
    for(int row=0;row<count;row+=9){
        if(!valid())return false;
        for(int slot=row;slot<row+9;++slot){
            copy(slot);
            // First access and dynamic containers can run engine callbacks.
            // Do not touch another slot once either half is no longer live.
            // Row boundaries are already guarded on both sides of the seam.
            if(slot!=row+8 && (slot%27==0 || resolved(slot)) && !valid())return false;
        }
    }
    return valid();
}
// Reject half-detached pairs even if a stale packet still has 27 valid slots.
inline bool liveSlots(BlockSource const& region,Preview const& v,Block const& block){
    auto t=v.target;
    auto a=liveActor(region,{t.x,t.y,t.z},block);
    if(!a)return false;
    if(a->getType()!=BlockActorType::Chest)return !v.mate;
    auto const& chest=static_cast<ChestBlockActor const&>(*a);
    if(!chest.mLargeChestPaired)return !v.mate && v.slots.size()==27;
    if(!v.mate || v.slots.size()!=54 || !pairDirection(t,*v.mate))return false;
    auto pair=livePartner(region,chest);
    if(!pair)return false;
    auto const& pos=pair->getPosition();
    return *v.mate==Target{t.dim,pos.x,pos.y,pos.z};
}
}
