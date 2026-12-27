#pragma once
#include "MachineInfo.h"
#include "LiveContainer.h"
#include "Growth.h"
#include <mc/entity/components_json_legacy/BreedableComponent.h>
#include <mc/entity/definitions/BreedableDefinition.h>
#include <mc/world/level/block/actor/BeehiveBlockActor.h>
#include <mc/world/level/block/actor/BrewingStandBlockActor.h>
#include <mc/world/level/block/actor/ComparatorBlockActor.h>
#include <mc/world/level/block/actor/CrafterBlockActor.h>
#include <mc/world/level/block/actor/FurnaceBlockActor.h>
#include <mc/world/level/block/actor/HopperBlockActor.h>
#include <mc/world/level/block/actor/MobSpawnerBlockActor.h>
#include <mc/world/level/BaseMobSpawner.h>
#include <mc/world/level/SpawnData.h>
#include <mc/world/level/dimension/Dimension.h>
#include <mc/world/redstone/circuit/CircuitSystem.h>
#include <mc/world/redstone/circuit/components/ComparatorCapacitor.h>
#include <mc/world/redstone/circuit/components/RepeaterCapacitor.h>

namespace peek {
inline CompoundTag const* blockStates(Block const& block);
inline int tagNumber(CompoundTag const& tag,std::string_view key,int fallback);

inline void addBreedInfo(Actor& a,MachineInfo& info){
    if(a.isPlayer() || !a.isInWorld() || !a.isAlive() || a.isBaby() || speciesName(a.getTypeName()).empty())return;
    if(auto c=a.getEntityContext().tryGetComponent<BreedableComponent>()){
        if(c->mLoveTimer<=0 && c->mBreedCooldown<=0){
            if(auto def=c->mStaticData){
                if((def->mTame && !a.isTame() && !a.getStatusFlag(ActorFlags::Tamed)) ||
                   (def->mRequireFullHealth && ActorAttribute::getHealth(a.getEntityContext())<a.getMaxHealth()))return;
            }
        }
        machines::breed(info,c->mLoveTimer,c->mBreedCooldown,c->mBreedCooldownTime);
    }
}
namespace machines {
// Only the owning world tick may read the circuit graph. No pointer
// escapes the call. A just-placed or just-broken block may have no component.
inline BaseCircuitComponent const* node(BlockSource& region,BlockPos const& pos){
    auto const& system=region.getDimension().mCircuitSystem;
    if(!system || system->mLockGraph)return nullptr;
    auto const& parts=system->mSceneGraph->mAllComponents;
    auto it=parts.find(pos);
    return it==parts.end() || !it->second || it->second->mRemoved?nullptr:it->second.get();
}
template<class T>
inline T const* circuit(BlockSource& region,BlockPos const& pos,CircuitComponentType type){
    auto c=node(region,pos);
    return c && c->getCircuitComponentType()==type?static_cast<T const*>(c):nullptr;
}
// Consumers expose their actual accepted strength. Never read a nearby
// wire, a container's comparator output, or the generic powered block.
inline int analog(BlockSource& region,BlockPos const& pos,Connector side){
    auto c=node(region,pos);
    if(!c)return -1;
    using C=CircuitComponentType;
    auto role=c->getCircuitComponentType();
    if(side==Connector::Input){
        if(role!=C::ConsumerComponent && role!=C::PistonConsumer)return -1;
    }else if(side==Connector::Output){
        if(role!=C::ProducerComponent && role!=C::PulseCapacitor &&
           role!=C::RedstoneTorchCapacitor && role!=C::RepeaterCapacitor)return -1;
    }else return -1;
    return measured(c->getStrength());
}
template<bool Owning>
inline MachineInfo read(BlockSource& region,BlockPos const& pos,BlockActor const* actor,Block const* sampled=nullptr){
    using T=BlockActorType;
    auto const& block=sampled?*sampled:region.getBlock(pos);
    auto id=types::base(block.getTypeName());
    auto value=[&](std::string_view field){
        auto states=blockStates(block);
        return states?tagNumber(*states,field,-1):-1;
    };
    if(id=="activator_rail" || id=="golden_rail" || id=="powered_rail"){
        int powered=value("rail_data_bit"),strength=-1;
        // The replicated bit only reports on/off. Read the actual rail component on the owner.
        if constexpr(Owning)if(powered==1)
            if(auto c=circuit<BaseCircuitComponent>(region,pos,CircuitComponentType::BaseRailTransporter))
                strength=c->getStrength();
        return rail(id=="activator_rail",powered,strength);
    }
    if(id=="redstone_wire")return wire(value("redstone_signal"));
    auto port=connector(id);
    int magnitude=-1;
    if constexpr(Owning)if(port!=Connector::None)magnitude=analog(region,pos,port);
    if(id=="powered_repeater" || id=="unpowered_repeater"){
        int locked=-1;
        if constexpr(Owning)if(auto c=circuit<RepeaterCapacitor>(region,pos,CircuitComponentType::RepeaterCapacitor))locked=c->mLocked;
        return powered(repeater(value("repeater_delay"),id=="powered_repeater",locked),magnitude);
    }
    if(id=="powered_comparator" || id=="unpowered_comparator"){
        int out=-1,rear=-1,side=-1;
        if constexpr(Owning){
            if(actor && tileType(*actor)==T::Comparator)out=static_cast<ComparatorBlockActor const&>(*actor).mOutput;
            if(auto c=circuit<ComparatorCapacitor>(region,pos,CircuitComponentType::ComparatorCapacitor)){
                rear=c->mRearStrength;
                side=c->mSideStrengths;
                if(c->mHasAnalogBeenSet){
                    rear=std::max(rear,c->mRearAnalogStrength);
                    side=std::max({side,c->mSideAnalogStrengthRight,c->mSideAnalogStrengthLeft});
                }
            }
        }
        return comparator(value("output_subtract_bit"),out,rear,side);
    }
    if(id=="hopper"){
        int cool=-1,move=-1;
        if constexpr(Owning)if(actor && tileType(*actor)==T::Hopper){
            auto const& h=static_cast<HopperBlockActor const&>(*actor);
            cool=std::max(0,h.mCooldownTime);
            move=cool;
        }
        return powered(hopper(value("toggle_bit"),cool,move),magnitude);
    }
    if(id=="crafter"){
        int mask=-1;
        if constexpr(Owning)if(actor && tileType(*actor)==T::Crafter)
            mask=int(static_cast<CrafterBlockActor const&>(*actor).mDisabledSlots->to_ulong());
        return powered(crafter(value("triggered_bit"),value("crafting"),mask),magnitude);
    }
    if(port!=Connector::None)return electric(id,magnitude,value);
    if(id=="bee_nest" || id=="beehive"){
        int bees=-1;
        if constexpr(Owning)if(actor && tileType(*actor)==T::Beehive)
            bees=int(static_cast<BeehiveBlockActor const&>(*actor).mOccupants->size());
        return hive(id=="bee_nest",value("honey_level"),bees);
    }
    if(!actor)return {};
    if(tileType(*actor)==T::MobSpawner && id=="mob_spawner"){
        // The client has a display mob, not the simulation countdown.
        auto const& base=static_cast<MobSpawnerBlockActor const&>(*actor).mSpawner;
        if(!base)return {};
        auto const& next=base->mNextSpawnData;
        auto const& name=next && !next->mActorId->mFullName->empty()?next->mActorId->mFullName.get():base->mActorDefId->mFullName.get();
        if constexpr(Owning)return spawner(name,base->mSpawnDelay,base->mActive);
        return spawner(name,-1,false);
    }
    if constexpr(Owning){
        if(tileType(*actor)==T::Furnace || tileType(*actor)==T::BlastFurnace || tileType(*actor)==T::Smoker){
            auto const& f=static_cast<FurnaceBlockActor const&>(*actor);
            return furnace(f.mLitTime,f.mLitDuration,f.mCookingProgress,f.mBurnInterval);
        }
        if(tileType(*actor)==T::BrewingStand){
            auto const& b=static_cast<BrewingStandBlockActor const&>(*actor);
            return brew(b.mBrewTime,b.mFuelAmount,b.mFuelTotal);
        }
    }
    return {};
}
}
#ifdef LL_PLAT_C
inline MachineInfo syncedMachine(BlockSource& region,Target t,int strength=-1){
    if(entityTarget(t))return {};
    BlockPos pos{t.x,t.y,t.z};
    if(!region.getChunkAt(pos))return {};
    return machines::powered(machines::read<false>(region,pos,liveActor(region,pos)),strength);
}
#endif
}
