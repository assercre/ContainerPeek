#pragma once
// Only borrow actors from the current, loaded region on the calling thread.
// A cached pair address is an identity check, never a source to dereference.
namespace peek {
inline BlockActor const* liveActor(BlockSource const& region,BlockPos const& pos,Block const& block){
    auto a=region.getBlockEntity(pos);
    if(!a || a->getPosition()!=pos || a->getType()!=block.getBlockType().getBlockEntityType())return nullptr;
    return a;
}
inline BlockActor const* liveActor(BlockSource const& region,BlockPos const& pos){
    if(!region.getChunkAt(pos))return nullptr;
    return liveActor(region,pos,region.getBlock(pos));
}
inline ChestBlockActor const* livePartner(BlockSource const& region,ChestBlockActor const& first){
    if(!first.mLargeChestPaired)return nullptr;
    auto const& here=first.getPosition();
    auto other=first.mLargeChestPairedPosition.get();
    if(!pairDirection({0,here.x,here.y,here.z},{0,other.x,other.y,other.z}))return nullptr;
    auto b=liveActor(region,other);
    if(!b || b!=first.mLargeChestPaired || b->getType()!=BlockActorType::Chest)return nullptr;
    auto pair=static_cast<ChestBlockActor const*>(b);
    if(pair->mLargeChestPaired!=&first || pair->mLargeChestPairedPosition.get()!=here ||
       bool(first.mPairLead)==bool(pair->mPairLead))return nullptr;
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
// Reject half-detached pairs even if a stale packet still has 27 valid slots.
inline bool liveSlots(BlockSource const& region,Preview const& v,Block const& block){
    auto t=v.target;
    auto a=liveActor(region,{t.x,t.y,t.z},block);
    if(!a)return false;
    if(a->getType()!=BlockActorType::Chest)return !v.mate;
    auto const& chest=static_cast<ChestBlockActor const&>(*a);
    if(!chest.mLargeChestPaired)return !v.mate && v.slots.size()==27;
    if(!v.mate || v.slots.size()!=54)return false;
    auto pair=livePartner(region,chest);
    if(!pair)return false;
    auto const& pos=pair->getPosition();
    return *v.mate==Target{t.dim,pos.x,pos.y,pos.z};
}
}
