#pragma once
#include "Preview.h"
#include "VillageSurvey.h"
#include <iterator>
#include <mc/world/actor/ActorFlags.h>
#include <mc/world/effect/MobEffectIds.h>
#include <mc/world/actor/ai/village/VillageManager.h>
#include <mc/world/actor/ai/village/Village.h>
#include <mc/world/actor/ai/village/POIInstance.h>
#include <mc/entity/components_json_legacy/DwellerComponent.h>
#include <mc/entity/components_json_legacy/TransformationComponent.h>

namespace peek::village {
inline uint8_t jobOf(Actor const& a){
    // Pre-Village & Pillage actors use broader, incompatible variant groups.
    return profession(a.getVariant(),types::base(a.getTypeName()).ends_with("_v2"));
}
inline void position(Info& r,BlockPos const& p){r.x=p.x;r.y=p.y;r.z=p.z;}
inline auto const& residents(Village const& v){
    return v.mDwellers.get()[size_t(DwellerRole::DwellingInhabitant)];
}
// A replacement can change any ordinal while keeping the same population,
// owner and POI, even twice within one tick. Always read the live list order.
inline auto rankedRow(Village const& town,Info& r,auto row){
    auto const& list=town.mClaimedPOIs.get();
    if(row!=list.end()){
        r.rank=uint32_t(std::distance(list.begin(),row))+1;
        r.claimed=uint32_t(list.size());
    }
    return row;
}
// Cache only a hint to the owner, so repeated site queries need not lock
// every villager's weak POI. Revalidate the exact claim before using a hint.
template<class Match>
inline auto siteRow(Village const& town,Info& r,uint64_t key,Match match){
    auto const& list=town.mClaimedPOIs.get();
    if(list.size()<12)return findResident(list,r,match);
    struct Entry {
        uint64_t key{};
        int64_t owner{};
        mce::UUID townId{};
    };
    static thread_local std::array<Entry,32> last{};
    auto& hit=last[((key>>4)^key^(key>>19))%last.size()];
    if(hit.key==key && hit.townId==town.mUniqueID.get()){
        auto item=list.find(ActorUniqueID{hit.owner});
        if(item!=list.end() && match(*item))return rankedRow(town,r,item);
    }
    auto it=findResident(list,r,match);
    if(it!=list.end())hit={key,it->first.rawID,town.mUniqueID.get()};
    return it;
}
inline std::optional<BlockPos> bedHead(BlockSource& region,BlockPos const& pos);
// Beds placed in quick succession can leave two registered POIs, one
// on each half. A live claim on the physical pillow wins. Use a foot's
// owner only when the pillow has no owner, in both lookup directions.
inline bool occupiedPillow(auto const& index,BlockPos const& pos){
    auto it=index.find(pos);
    return it!=index.end() && it->second && it->second->mType==POIType::Bed && it->second->mOwnerCount;
}
inline std::optional<BlockPos> claimedPillow(BlockSource& region,BlockPos const& pos,auto const& index){
    auto head=bedHead(region,pos);
    if(!head)return {};
    if((head->x!=pos.x || head->y!=pos.y || head->z!=pos.z) && occupiedPillow(index,*head))return {};
    return head;
}
inline void membership(Actor& a,BlockSource& region,Info& r,VillagerSites* sites){
    // Resolve each sample from scratch even if the caller reuses its
    // output buffers after a removal, transfer or world reload.
    r.population=r.rank=r.claimed=0;
    if(sites)*sites={};
    auto dweller=a.getEntityContext().tryGetComponent<DwellerComponent>();
    auto* manager=region.getDimension().mVillageManager.get();
    if(!manager || !dweller || !a.hasUniqueID())return;
    auto const& towns=manager->mVillages.get();
    auto found=towns.find(dweller->mDwellingUniqueID.get());
    if(found==towns.end() || !found->second)return;
    auto const& town=*found->second;
    auto const& id=a.getOrCreateUniqueID();
    // Loaded dwellers can keep mHasJoinedDwelling=false until their next
    // AI join. Use the saved village ID and confirm actual membership.
    auto const& people=residents(town);
    if(!dweller->mHasJoinedDwelling && people.find(id)==people.end())return;
    r.population=uint32_t(people.size());
    auto row=rankedRow(town,r,town.mClaimedPOIs.get().find(id));
    if(!sites || row==town.mClaimedPOIs.get().end())return;
    // Only the two handles claimed by this villager, never the closest POI.
    auto resolve=[&](POIType kind)->std::optional<Target>{
        auto claim=row->second[size_t(kind)].lock();
        if(!claim || claim->mType!=kind || !claim->mOwnerCount)return {};
        auto pos=claim->mPosition.get();
        auto const& index=manager->mClusteredPOIs.get()[size_t(kind)];
        auto it=index.find(pos);
        if(it==index.end() || it->second.get()!=claim.get())return {};
        if(kind==POIType::Bed){
            auto head=claimedPillow(region,pos,index);
            if(!head)return {};
            pos=*head;
        }else{
            if(!region.getChunkAt(pos))return {};
            auto block=types::base(region.getBlock(pos).getTypeName());
            if(!work(block) || !jobMatches(r.job,block))return {};
        }
        return Target{int(region.getDimensionId()),pos.x,pos.y,pos.z};
    };
    sites->job=resolve(POIType::Jobsite);
    sites->bed=resolve(POIType::Bed);
}
// Only an owning world is allowed to supply remaining transformation ticks.
// A remote client sees variant and shaking flags, never an invented timer.
inline std::optional<Info> describe(Actor& a,BlockSource* owning,VillagerSites* sites=nullptr){
    auto id=types::base(a.getTypeName());
    if((!villager(id) && !zombie(id)) || !a.isInWorld() || !a.isAlive())return {};
    Info r;
    r.job=jobOf(a);
    if(villager(id)){
        position(r,a.getFeetBlockPos());
        if(owning)membership(a,*owning,r,sites);
    }else{
        auto change=owning?a.getEntityContext().tryGetComponent<TransformationComponent>():nullptr;
        if(a.getStatusFlag(ActorFlags::Converting) || a.getStatusFlag(ActorFlags::Shaking) ||
           (change && id=="zombie_villager_v2")){
            r.state=State::Curing;
            if(change)r.seconds=secondsLeft(change->mDelayTicks);
        }else r.state=a.getEffect(unsigned(MobEffectIds::Weakness))?State::NeedsApple:State::NeedsWeakness;
    }
    return r;
}
inline std::optional<BlockPos> otherHalf(BlockSource& region,BlockPos const& pos,Block const& b,Block const** resolved=nullptr){
    BlockPos other{};
    if(!b.getBlockType().getSecondPart(region,pos,other) || !region.getChunkAt(other) ||
       !adjacentBed(other.x-pos.x,other.y-pos.y,other.z-pos.z))return {};
    auto const& next=region.getBlock(other);
    BlockPos back{};
    if(next.getTypeName()!=b.getTypeName() || !next.getBlockType().getSecondPart(region,other,back) ||
       back.x!=pos.x || back.y!=pos.y || back.z!=pos.z)return {};
    if(resolved)*resolved=&next;
    return other;
}
// A bed's crosshair hit remains the packet target. Its head is the only
// anchor for ownership, the coloured box and the line in either direction.
// Return the validated block to the current caller only. Reuse that exact
// block for its outline without another lookup or storing it across frames.
inline std::optional<BlockPos> resolveBed(BlockSource& region,BlockPos const& pos,Block const*& resolved){
    resolved=nullptr;
    if(!region.getChunkAt(pos))return {};
    auto const& block=region.getBlock(pos);
    if(!bed(types::base(block.getTypeName())))return {};
    auto headBit=[](Block const& b){
        auto state=blockStates(b);
        return state?tagNumber(*state,"head_piece_bit",-1):-1;
    };
    int bit=headBit(block);
    if(bit==1){resolved=&block;return pos;}
    if(bit!=0)return {};
    Block const* pillow=nullptr;
    auto other=otherHalf(region,pos,block,&pillow);
    if(!other || headBit(*pillow)!=1)return {};
    resolved=pillow;
    return other;
}
inline std::optional<BlockPos> bedHead(BlockSource& region,BlockPos const& pos){
    Block const* ignored=nullptr;
    return resolveBed(region,pos,ignored);
}
// Owner tick only. Look up a single site in the dimension's index. Do not
// load chunks, open inventories, or guess ownership from nearby actors.
inline std::optional<Info> lookupSite(Level& level,BlockSource& region,BlockPos const& pos){
    if(!region.getChunkAt(pos))return {};
    auto const& block=region.getBlock(pos);
    auto id=types::base(block.getTypeName());
    bool isBed=bed(id);
    if(!isBed && !work(id))return {};
    auto* manager=region.getDimension().mVillageManager.get();
    if(!manager)return Info{State::Unavailable};
    auto kind=isBed?POIType::Bed:POIType::Jobsite;
    auto const& sites=manager->mClusteredPOIs.get()[size_t(kind)];
    auto anchor=isBed?bedHead(region,pos):std::optional<BlockPos>{pos};
    if(!anchor)return Info{State::Unavailable};
    auto it=sites.find(*anchor);
    if(isBed && (it==sites.end() || !it->second || !it->second->mOwnerCount)){
        if(auto other=otherHalf(region,*anchor,region.getBlock(*anchor));other && occupiedPillow(sites,*other))
            it=sites.find(*other);
    }
    if(it==sites.end() || !it->second)return Info{State::Vacant};
    auto const& site=*it->second;
    if(site.mType!=kind)return Info{State::Unavailable};
    if(!site.mOwnerCount)return Info{State::Vacant};
    // Deserialised POIs can lack their transient village back-pointer.
    // The dimension's index and the owner's weak claim still identify the
    // same instance. Cache only the last village ID, never a world pointer.
    auto const& towns=manager->mVillages.get();
    static thread_local std::optional<mce::UUID> recent;
    Info r{State::Unloaded};
    auto match=[&](auto const& pair){
        return pair.second[size_t(kind)].lock().get()==&site;
    };
    std::optional<ActorUniqueID> owner;
    auto locate=[&](Village const& v){
        auto row=siteRow(v,r,reinterpret_cast<uintptr_t>(&site),match);
        if(row==v.mClaimedPOIs.get().end())return false;
        owner=row->first;
        return true;
    };
    Village const* town=nullptr;
    if(recent){
        auto it=towns.find(*recent);
        if(it!=towns.end() && it->second)town=it->second.get();
    }
    if(!town || !locate(*town)){
        // Search only registered claims. A neighbouring village or a bed
        // at an old coordinate is never evidence that this is the owner.
        auto* tried=town;
        town=nullptr;
        for(auto const& [key,candidate]:towns){
            if(!candidate || candidate.get()==tried)continue;
            if(!locate(*candidate))continue;
            recent=key;
            town=candidate.get();
            break;
        }
    }
    if(!town || !owner)return Info{State::Unavailable};
    auto const& people=residents(*town);
    r.population=uint32_t(people.size());
    auto actor=level.fetchEntity(*owner,false);
    if(actor && actor->isInWorld() && actor->isAlive() && int(actor->getDimensionId())==int(region.getDimensionId())
       && villager(types::base(actor->getTypeName())) && actor->getRuntimeID().rawID){
        r.state=State::Linked;
        r.job=jobOf(*actor);
        position(r,actor->getFeetBlockPos());
        r.runtime=actor->getRuntimeID().rawID;
    }else if(auto old=people.find(*owner);old!=people.end()){
        r.state=State::LastKnown;
        position(r,old->second.mLastSavedPosition.get());
    }
    return r;
}
} // namespace peek::village
