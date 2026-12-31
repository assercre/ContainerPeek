#pragma once
#include "ChestReturn.h"
#include <mutex>
#include <mc/world/level/chunk/LevelChunk.h>

namespace peek {
// The two weak control blocks distinguish even a same-address replacement.
// Acquire them only on a new live receipt. Do not block gameplay, retain
// world objects or read a container's contents from the client level.
inline ChestReturn::Lifetime chestLifetime(BlockSource const& region,Target t){
    BlockPos pos{t.x,t.y,t.z};
    auto* chunk=region.getChunkAt(pos);
    if(!chunk)return {};
    ChunkBlockPos key{pos,short(region.getMinHeight())};
    std::shared_ptr<BlockActor> owner;
    {
        std::unique_lock lock(chunk->mBlockEntityAccessLock.get(),std::try_to_lock);
        if(!lock)return {};
        auto const& actors=chunk->mBlockEntities->mMap.get();
        auto it=actors.find(key);
        if(it==actors.end())return {};
        owner=it->second;
    }
    if(!owner || owner.get()!=liveActor(region,pos) || owner->getPosition()!=pos ||
       owner->getType()!=BlockActorType::Chest || pendingLoot(*owner))return {};
    return owner;
}
inline bool chestOwnerMatches(BlockSource const& region,Target t,ChestReturn::Lifetime const& lifetime){
    auto owner=lifetime.lock();
    return owner && owner.get()==region.getBlockEntity({t.x,t.y,t.z});
}
inline bool stillPaired(BlockSource const& region,ChestReturn::Entry const& saved){
    auto const& v=*saved.sample;
    auto current=[&](Target t,ChestReturn::Lifetime const& owner){
        auto held=owner.lock();
        if(!held)return false;
        auto a=liveActor(region,{t.x,t.y,t.z});
        return a && a==held.get() && a->getType()==BlockActorType::Chest && !pendingLoot(*a) &&
               region.getBlock({t.x,t.y,t.z}).getTypeName()==saved.id;
    };
    // The handoff already verified the bidirectional link this callback.
    return current(v.target,saved.left) && current(*v.mate,saved.right);
}
}
