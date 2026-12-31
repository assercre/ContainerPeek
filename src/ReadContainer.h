#pragma once
#include "Sdk.h"
#ifdef LL_PLAT_S
#include "ReadPerf.h"
#endif
#include "Preview.h"
#include "Sight.h"
#include <mc/world/level/block/actor/FurnaceBlockActor.h>
#include <mc/world/level/block/actor/CauldronBlockActor.h>
#include <mc/world/level/block/actor/BeaconBlockActor.h>
#include <mc/world/level/block/actor/NoteBlockActor.h>
#include <mc/world/level/block/actor/CampfireBlockActor.h>
#include <mc/world/level/block/actor/FlowerPotBlockActor.h>
#include <mc/world/level/block/actor/DecoratedPotBlockActor.h>
#include <mc/world/level/block/actor/BrushableBlockActor.h>
#include <mc/world/level/block/Block.h>
#include <mc/world/inventory/EnderChestContainer.h>
#include <mc/world/containers/FullContainerName.h>
#include <mc/world/containers/IContainerRegistryAccess.h>
#include <mc/entity/components_json_legacy/ContainerComponent.h>
#include <mc/entity/components_json_legacy/HopperComponent.h>
#include <mc/legacy/ActorRuntimeID.h>
#include <mc/world/level/block/actor/ItemFrameBlockActor.h>
#ifdef LL_PLAT_C
#include <mc/world/level/block/actor/ShelfBlockActor.h>
#include <mc/world/level/storage/GameRules.h>
#include <mc/world/level/storage/GameRule.h>
#include <mc/common/Brightness.h>
#endif
#include <mc/entity/components/AgeableComponent.h>
#include "Growth.h"
#include "ReadMachines.h"
#include "ReadVillage.h"
#include "ReadMob.h"
#include <mc/world/item/Item.h>
#include <mc/deps/nbt/CompoundTagVariant.h>
namespace peek { inline std::string tagText(CompoundTag const&,std::string_view,size_t); }
#include "HeadWater.h"

namespace peek {
inline Target asTarget(Player const& p, BlockPos const& b) {
    return {static_cast<int>(p.getDimensionId()),b.x,b.y,b.z};
}
inline Sight playerSight(Player const& p, HitResult const& hit, double range) {
    range=std::min(range,bodyReach);
    auto dim=int(p.getDimensionId());
    auto eye=p.getHeadPos();
    auto dir=p.getViewVector();
    std::optional<Target> direct;
    if (hit.mType==HitResultType::Tile) direct=asTarget(p,hit.mBlock);
    if (hit.mType==HitResultType::Entity) {
        auto actor=hit.getEntity();
        if (actor && !actor->isPlayer()) direct=forEntity(dim,actor->getRuntimeID().rawID);
    }
    if (hit.mType==HitResultType::Tile || hit.mType==HitResultType::Entity) {
        auto distance=std::hypot(double(hit.mPos.x)-eye.x,double(hit.mPos.y)-eye.y,double(hit.mPos.z)-eye.z);
        if(!std::isfinite(distance) || distance>range+.001)direct.reset();
        range=std::min(range,distance);
    }
    return sightLine(dim,direct,{eye.x,eye.y,eye.z},{dir.x,dir.y,dir.z},range);
}
inline std::optional<Target> aimAt(BlockSource const& region,Sight const& ray) {
    return resolveSight(ray,[&](Target t){return chestMate(region,t);});
}
inline int tagNumber(CompoundTag const& tag,std::string_view key,int fallback=0) {
    auto it=tag.mTags.find(key);
    return it!=tag.mTags.end() && it->second.is_number_integer()?int(it->second):fallback;
}
inline std::string tagText(CompoundTag const& tag,std::string_view key,size_t limit) {
    auto it=tag.mTags.find(key);
    if (it==tag.mTags.end() || !it->second.hold(Tag::String)) return {};
    std::string_view text=it->second.get<StringTag>();
    if (text.size()>limit) {
        while (limit && (static_cast<unsigned char>(text[limit])&192)==128) --limit;
        text=text.substr(0,limit);
    }
    return std::string(text);
}
template<class Callback>
inline void forItems(CompoundTag const& tag,std::string_view key,int limit,Callback fn) {
    auto it=tag.mTags.find(key);
    if (it==tag.mTags.end() || !it->second.is_array()) return;
    for (auto const& val:it->second.get<ListTag>()) {
        if (--limit<0) break;
        if (val && val->getId()==Tag::Compound) fn(val->as<CompoundTag>());
    }
}
inline void readDisplayFields(ItemStackBase const& s,Slot& out) {
#ifdef LL_PLAT_S
    readperf::mark(readperf::Durability);
#endif
    if(s.mItem)out.maxStack=s.getMaxStackSize();
    if (s.mItem && s.isDamageableItem()) {
#ifdef LL_PLAT_S
        if(auto* trace=readperf::Span::current)trace->wear=true;
#endif
        out.maximum=uint16_t(std::max(0,int(s.mItem->getMaxDamage())));
        out.damage=uint16_t(std::clamp(int(s.getDamageValue()),0,int(out.maximum)));
    }
#ifdef LL_PLAT_S
    readperf::mark(readperf::Tags);
#endif
    if (!s.mUserData) return;
    auto const& tag=*s.mUserData;
    out.repair=std::max(0,tagNumber(tag,"RepairCost"));
    out.unbreakable=tagNumber(tag,"Unbreakable")!=0;
    auto display=tag.mTags.find("display");
    if (display!=tag.mTags.end() && display->second.hold(Tag::Compound)) {
        out.title=tagText(display->second.get<CompoundTag>(),"Name",256);
        for (auto const& line:s.getCustomLore()) {
            if (out.lore.size()+line.size()+1>1024) break;
            if (!out.lore.empty()) out.lore+='\n';
            out.lore+=line;
        }
    }
    forItems(tag,"ench",32,[&](CompoundTag const& en) {
        auto id=tagNumber(en,"id",-1),lvl=tagNumber(en,"lvl");
        if (id>=0 && id<=32767 && lvl>0 && lvl<=32767)
            out.enchants.push_back({int16_t(id),int16_t(lvl)});
    });
}
// Root rows are collected before descending. A malicious list cannot
// displace its siblings or exceed the total per-stack traversal budget.
struct NestedBudget {
    int left=128;
#ifdef LL_PLAT_C
    static constexpr int levels=3;
#else
    static inline thread_local int levels=1; // Legacy wire format; scoped override for negotiated nested reads.
#endif
};
inline void readNested(CompoundTag const& tag,Slot& out,Level* level,int depth,NestedBudget& budget);
inline void appendInner(StoredItem& item,CompoundTag const* tag,ItemStackBase const* live,
                        Level* level,int depth,NestedBudget& budget){
    if(!tag || depth>=NestedBudget::levels || budget.left<=0 || !nestedLimit(item.id))return;
    Slot inner{item.id,item.count,item.aux,item.foil};
    if(live)readDisplayFields(*live,inner);
    else {
        auto display=tag->mTags.find("display");
        if(display!=tag->mTags.end() && display->second.hold(Tag::Compound))
            inner.title=tagText(display->second.get<CompoundTag>(),"Name",256);
    }
    readNested(*tag,inner,level,depth+1,budget);
    if(!inner.contents.empty())item.nestedDetail.push_back(std::move(inner));
}
// Only an owning world resolves dynamic containers. No writes, creating
// inventory objects or sending bundle IDs to other players.
inline bool readBundle(Level& level,CompoundTag const& tag,Slot& out,int depth,NestedBudget& budget){
    auto it=tag.mTags.find("bundle_id");
    if(it==tag.mTags.end() || !it->second.is_number_integer())return false;
    FullContainerName name{};
    name.mName=ContainerEnumName::DynamicContainer;
    name.mDynamicId.get()=uint32_t(int(it->second));
    auto registry=level.getContainerRegistryAccess();
    auto storage=registry->getBackingContainer(name);
    if(!storage)return false;
    auto const& data=static_cast<Container const&>(*storage);
    int count=std::clamp(data.getContainerSize(),0,64);
    std::array<ItemStackBase const*,64> child{};
    for(int i=0;i<count && budget.left>0;++i){
        auto const& item=data.getItem(i);
        if(!item.mItem || !item.mCount || item.isNull())continue;
        auto id=item.getTypeName();
        if(!validId(id))continue;
        auto j=out.contents.size();
        child[j]=&item;
        out.contents.push_back({uint8_t(j),std::move(id),item.mCount,item.getAuxValue(),item.isEnchanted()});
        --budget.left;
    }
    for(size_t i=0;i<out.contents.size() && budget.left>0;++i){
        auto ptr=child[i];
        if(ptr && ptr->mUserData)appendInner(out.contents[i],&*ptr->mUserData,ptr,&level,depth,budget);
    }
    return !out.contents.empty();
}
inline void readNested(CompoundTag const& tag,Slot& out,Level* level,int depth,NestedBudget& budget){
    if(depth>NestedBudget::levels || budget.left<=0)return;
    if(level && isBundle(out.id) && readBundle(*level,tag,out,depth,budget))return;
    std::array<CompoundTag const*,64> child{};
    int limit=int(nestedLimit(out.id));
    if(limit<=0 || limit>64)return;
    uint64_t occupied=0;
    int ordinal=0;
    auto add=[&](CompoundTag const& item) {
        if(!budget.left)return;
        int index=tagNumber(item,"Slot",ordinal++), count=tagNumber(item,"Count");
        auto name=tagText(item,"Name",maxName);
        if (index<0 || index>=limit || (occupied&(1ull<<index)) || count<=0 || count>255 || !validId(name)) return;
        occupied|=1ull<<index;
        auto meta=item.mTags.find("tag");
        bool glow=meta!=item.mTags.end() && meta->second.hold(Tag::Compound)
            && meta->second.get<CompoundTag>().contains("ench");
        if(meta!=item.mTags.end() && meta->second.hold(Tag::Compound))child[index]=&meta->second.get<CompoundTag>();
        --budget.left;
        out.contents.push_back({uint8_t(index),std::move(name),uint8_t(count),int16_t(tagNumber(item,"Damage")),glow});
    };
    for (auto key:{"Items","storage_item_component_content","bundle_contents"}) {
        if (!out.contents.empty()) break;
        ordinal=0;
        forItems(tag,key,limit,add);
    }
    if (out.contents.empty() && limit==1) {
        for(auto key:{"item","Item","RecordItem","book"}) {
            auto it=tag.mTags.find(key);
            if(it!=tag.mTags.end() && it->second.hold(Tag::Compound)) {
                ordinal=0;
                add(it->second.get<CompoundTag>());
                if(!out.contents.empty()) break;
            }
        }
    }
    for(auto& entry:out.contents){
        if(!budget.left)break;
        appendInner(entry,child[entry.index],nullptr,level,depth,budget);
    }
}
inline void readDisplay(ItemStackBase const& s,Slot& out,Level* level=nullptr) {
    readDisplayFields(s,out);
    if(!s.mUserData || !nestedLimit(out.id))return;
    NestedBudget budget;
    readNested(*s.mUserData,out,level,1,budget);
}
inline Slot displaySlot(ItemStackBase const& s) {
    if(!s.mCount || !s.mItem || s.isNull()) return {};
    auto id=s.getTypeName();
    if(!validId(id)) id="containerpeek:unknown";
    Slot result{std::move(id),s.mCount,s.getAuxValue(),s.isEnchanted()};
    readDisplay(s,result);
    return result;
}
#ifdef LL_PLAT_C
// Bedrock synchronizes displayed items for rendering. Only
// inspect the direct crosshair hit, never a block through or behind it.
inline std::optional<Preview> displayedItems(BlockSource const& region,Target target) {
    auto const* actor=liveActor(region,{target.x,target.y,target.z});
    if(!actor) return {};
    auto type=actor->getType();
    if(type==BlockActorType::Shelf) {
        auto const& shelf=static_cast<ShelfBlockActor const&>(*actor);
        if(shelf.getContainerSize()!=3) return {};
        Preview snapshot{target,false,{}};
        snapshot.slots.resize(3);
        bool occupied=false;
        for(int i=0;i<3;++i) {
            auto& slot=snapshot.slots[i];
            slot=displaySlot(shelf.getItem(i));
            occupied|=slot.count!=0;
        }
        if(!occupied) return {};
        return snapshot;
    }
    if(type!=BlockActorType::ItemFrame && type!=BlockActorType::GlowItemFrame) return {};
    auto const& frame=static_cast<ItemFrameBlockActor const&>(*actor);
    auto slot=displaySlot(frame.mItem.get());
    if(!slot.count) return {};
    Preview snapshot{target,false,{}};
    snapshot.slots.push_back(std::move(slot));
    return snapshot;
}
#endif
inline bool supported(BlockActorType type) {
    using T=BlockActorType;
    switch(type) {
        case T::Chest: case T::BarrelBlock: case T::ShulkerBox:
        case T::Dispenser: case T::Dropper: case T::Crafter:
        case T::Hopper: case T::BrewingStand: case T::Furnace:
        case T::BlastFurnace: case T::Smoker: case T::ChiseledBookshelf:
        case T::Jukebox: case T::Lectern: case T::DecoratedPot: case T::Beacon:
        case T::DataDriven: case T::ItemFrame: case T::GlowItemFrame:
        case T::EnderChest: case T::Campfire: case T::FlowerPot: case T::Shelf:
        case T::Cauldron: case T::ChemistryTable: case T::BrushableBlock: return true;
        default: return false;
    }
}
inline bool pendingLoot(BlockActor const& a) {
    using T=BlockActorType;
    switch(a.getType()) {
        case T::Chest: case T::BarrelBlock: case T::ShulkerBox:
        case T::Dispenser: case T::Dropper: case T::Crafter:
        case T::DecoratedPot: case T::Jukebox: case T::BrushableBlock:
            return !static_cast<RandomizableBlockActorContainerBase const&>(a).mLootTable->empty();
        default: return false;
    }
}
inline Container const* inventory(BlockActor const& actor) {
    if (actor.getType()==BlockActorType::DecoratedPot) return &static_cast<DecoratedPotBlockActor const&>(actor);
    if (actor.getType()==BlockActorType::BrushableBlock) return &static_cast<BrushableBlockActor const&>(actor);
    auto main=actor._getMainComponent();
    return main ? main->getContainer() : nullptr;
}
inline Slot worldSlot(Level& level,ItemStackBase const& stack,bool details=true) {
    if(!stack.mCount || !stack.mItem || stack.isNull())return {};
#ifdef LL_PLAT_S
    readperf::mark(readperf::Identity);
#endif
    auto id=stack.getTypeName();
    if(!validId(id))id="containerpeek:unknown";
    auto aux=stack.getAuxValue();
#ifdef LL_PLAT_S
    readperf::mark(readperf::Glint);
#endif
    Slot slot{std::move(id),stack.mCount,aux,stack.isEnchanted()};
    if(!details && stack.mUserData && nestedLimit(slot.id)){
        readDisplayFields(stack,slot);
        slot.deferred=true;
        // The hover reader still owns the recursive details. Count only the
        // direct occupied indices needed for a badge on the closed box.
        if(slot.id.ends_with("shulker_box")){
            unsigned used=0;
            for(auto key:{"Items","storage_item_component_content"}){
                int ordinal=0;
                forItems(*stack.mUserData,key,27,[&](CompoundTag const& row){
                    int i=tagNumber(row,"Slot",ordinal++),n=tagNumber(row,"Count");
                    if(i>=0 && i<27 && n>0 && n<=255)used|=1u<<i;
                });
                if(used)break;
            }
            slot.outerUsage=int8_t(std::popcount(used));
        }
    }else readDisplay(stack,slot,&level);
#ifdef LL_PLAT_S
    readperf::mark(readperf::Slots);
#endif
    return slot;
}
inline void readCargo(Level& level,Preview& p,Container const& data,int n,DetailRead details) {
    p.slots.resize(n);
    if(!p.pendingLoot) for(int i=0;i<n;++i)
        p.slots[i]=worldSlot(level,data.getItem(i),details.wants(i));
}
inline std::optional<Preview> inspectActor(Level& level,Target target,Player const* viewer,bool machinesEnabled,
                                           BlockSource* townRegion=nullptr,DetailRead details={}) {
    auto actor=level.getRuntimeEntity(ActorRuntimeID{runtimeId(target)},false);
    if (!actor || actor->isPlayer() || int(actor->getDimensionId())!=target.dim || !actor->isInWorld()
        || actor->getRuntimeID().rawID!=runtimeId(target)) return {};
    auto const& name=actor->getTypeName();
    std::string_view type=name;
    if (type.starts_with("minecraft:")) type.remove_prefix(10);
    Preview p{target,false,{}};
    if(townRegion && (village::villager(type) || village::zombie(type))){
        p.resident=village::describe(*actor,townRegion,&p.sites);
        if(!p.resident)return {};
        return p;
    }
    if(townRegion)if(auto change=mobChange(*actor,true)){
        if(village::soaking(change->state) && !village::wetHead(*actor,*townRegion))return {};
        p.resident=change;return p;
    }
    if(type=="sulfur_cube"){
        auto const& block=actor->getCarriedItem();
        if(block.isNull() || !block.mItem || !block.mCount)return {};
        p.slots.push_back(worldSlot(level,block,details.wants(0)));
        return p;
    }
    if(type=="armor_stand") {
        using Armor=SharedTypes::Legacy::ArmorSlot;
        p.slots.reserve(6);
        auto add=[&](ItemStackBase const& item){
            p.slots.push_back(worldSlot(level,item,details.wants(int(p.slots.size()))));
        };
        for(auto pos:{Armor::Head,Armor::Torso,Armor::Legs,Armor::Feet})add(actor->getArmor(pos));
        add(actor->getCarriedItem());
        add(actor->getOffhandSlot());
        return p;
    }
    auto component=actor->getEntityContext().tryGetComponent<ContainerComponent>();
    if(!component || component->mPrivate ||
       (component->mRestrictToOwner && (!viewer || actor->getOwnerId().rawID!=viewer->getOrCreateUniqueID().rawID))) return {};
    auto const& data=static_cast<Container const&>(component->mContainer.get());
    int n=data.getContainerSize();
    if(n<=0 || n>int(maxSlots)) return {};
    if(livestock::nautilus(type) && component->mLootTable->empty()){
        if(!actor->isTame() && !actor->getStatusFlag(ActorFlags::Tamed))return {};
        readCargo(level,p,data,std::min(2,n),details);
        p.slots.resize(2);
        if(!p.slots[1].count){
            auto const& body=actor->getArmor(SharedTypes::Legacy::ArmorSlot::Body);
            if(body.mCount && body.mItem && !body.isNull() && body.getTypeName().ends_with("_nautilus_armor"))
                p.slots[1]=worldSlot(level,body,details.wants(1));
        }
        return p;
    }
    // Vanilla camel and camel husk only expose equipment slot zero.
    if(livestock::camel(type))n=1;
    // Pack mounts retain an inventory component even before a chest is fitted.
    // Do not visit any cargo slot until the owner confirms the chest.
    if(livestock::packMount(type) && !actor->getStatusFlag(ActorFlags::Chested)){
        if(!livestock::saddleMount(type) || !component->mLootTable->empty())return {};
        auto const& gear=data.getItem(0);
        if(!gear.mCount || !gear.mItem || gear.isNull() || types::base(gear.getTypeName())!="saddle")return {};
        p.slots.push_back(worldSlot(level,gear,details.wants(0)));
        return p;
    }
    p.pendingLoot=!component->mLootTable->empty();
    readCargo(level,p,data,n,details);
    // Powered activator rails remove the hopper component. Read only on the owner.
    if(machinesEnabled && type=="hopper_minecart" && n==5 && !p.pendingLoot)
        p.machine=machines::hopperCart(!actor->getEntityContext().tryGetComponent<HopperComponent>());
    return p;
}
// Called only on the owning world's tick thread. No open, loot generation,
// inventory transaction, or mutable reference to a slot is needed.
inline CompoundTag const* blockStates(Block const& block) {
    auto const& fields=block.mSerializationId.get().mTags;
    auto it=fields.find("states");
    if(it==fields.end() || !it->second.hold(Tag::Compound)) return nullptr;
    return &it->second.get<CompoundTag>();
}
// Reads the replicated block and public block-actor fields only. Client
// fallbacks never infer an empty inventory from a missing slot packet.
template<bool Owning>
inline std::optional<Preview> publicStatus(Level* world,BlockSource& region,Target const& target,BlockPos const& pos,BlockActor const* actor,bool progress,Block const* sampled=nullptr) {
    if(actor && actor->getType()==BlockActorType::Music) {
        auto const& note=static_cast<NoteBlockActor const&>(*actor);
        auto pitch=unsigned(note.mNote);
        if(pitch>24)return {};
        using Instrument=SharedTypes::v1_26_20::NoteBlockInstrument;
        static_assert(unsigned(Instrument::Harp)==0 && unsigned(Instrument::Bell)==6 &&
                      unsigned(Instrument::Chime)==8 && unsigned(Instrument::CowBell)==11 &&
                      unsigned(Instrument::Pling)==15 && unsigned(Instrument::Trumpet)==16 &&
                      unsigned(Instrument::Zombie)==20 && unsigned(Instrument::None)==26);
        // Read the engine's chosen instrument, including custom blocks and
        // head overrides. Neither tuning nor triggering the block is necessary.
        auto instrument=NoteBlockActor::getInstrument(region,pos).value_or(Instrument::None);
        Preview p{target,false,{}};
        p.info=BlockInfo{InfoKind::Note,uint8_t(pitch),uint8_t(instrument)};
        if(!p.info->valid(0))return {};
        return p;
    }
    if((progress && (!actor || actor->getType()==BlockActorType::Cauldron)) || (actor && actor->getType()==BlockActorType::Beacon)) {
        auto const& block=sampled?*sampled:region.getBlock(pos);
        std::string_view id=block.getTypeName();
        if(id.starts_with("minecraft:")) id.remove_prefix(10);
        Preview p{target,false,{}};
        if(id=="composter") {
            auto states=blockStates(block);
            int fill=states?tagNumber(*states,"composter_fill_level",-1):-1;
            if(fill<0 || fill>8) return {};
            p.info=BlockInfo{InfoKind::Compost,uint8_t(fill)};
            return p;
        }
        if(id=="cauldron" || id=="lava_cauldron" || id=="powder_snow_cauldron") {
            auto states=blockStates(block);
            int fill=states?tagNumber(*states,"fill_level",-1):-1;
            if(fill<0 || fill>6) return {};
            auto liquid=tagText(*states,"cauldron_liquid",24);
            if(id=="lava_cauldron") liquid="lava";
            if(id=="powder_snow_cauldron") liquid="powder_snow";
            if(actor && actor->getType()==BlockActorType::Cauldron) {
                auto const& c=static_cast<CauldronBlockActor const&>(*actor);
                p.info=cauldron(fill,liquid,c.mPotionId,int(c.mPotionType),c.mHasCustomColor,c.mCustomColor);
            } else p.info=cauldron(fill,liquid,-1,-1,false,0);
            return p;
        }
        if(actor && actor->getType()==BlockActorType::Beacon) {
            auto const& b=static_cast<BeaconBlockActor const&>(*actor);
            p.info=beaconInfo(b.mNumLevels,b.mPrimaryEffectId,b.mSecondaryEffectId);
            if constexpr(!Owning)return p;
            p.slots.resize(1);
            auto const& inv=static_cast<Container const&>(b);
            if(inv.getContainerSize()>0) p.slots[0]=worldSlot(*world,inv.getItem(0));
            return p;
        }
    }
    return {};
}
#ifdef LL_PLAT_C
inline BlockInfo pumpkinEstimate(BlockSource& region,BlockPos const& pos,int stage){
    PumpkinPatch patch;
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z){
        BlockPos spot{pos.x+x,pos.y,pos.z+z};
        if(!region.getChunkAt(spot)){patch.complete=false;continue;}
        auto const& soil=region.getBlock(BlockPos{spot.x,pos.y-1,spot.z});
        bool wet=false;
        if(types::base(soil.getTypeName())=="farmland"){
            if(auto states=blockStates(soil))wet=tagNumber(*states,"moisturized_amount",0)>0;
        }
        patch.visit(x,z,region.getBlock(spot).getTypeName(),soil.getTypeName(),wet);
    }
    auto const& rules=region.getLevel().getGameRules().mGameRules.get();
    constexpr auto idx=size_t(GameRules::GameRulesIndex::RandomTickSpeed);
    int speed=1;
    if(idx<rules.size()){
        auto const& rule=rules[idx];
        auto const& name=rule.mName.get();
        if(name=="randomtickspeed" || name=="randomTickSpeed" || name=="random_tick_speed")
            if(auto n=std::get_if<int>(&rule.mValue.get());n && *n>=0)speed=*n;
    }
    auto light=region.getBrightnessPair(pos);
    int sky=int(light.sky->mValue)-int(region.getDimension().mSkyDarken->mValue);
    return patch.status(stage,std::max(sky,int(light.block->mValue)),speed);
}
inline std::optional<Preview> syncedBlock(BlockSource& region,Target t,bool progress,bool machinesEnabled=true) {
    if(entityTarget(t))return {};
    BlockPos pos{t.x,t.y,t.z};
    if(!region.getChunkAt(pos))return {};
    auto const& block=region.getBlock(pos);
    auto actor=liveActor(region,pos,block);
    // All three readers run synchronously on this same client sample.
    if(!progress && !machinesEnabled && !actor)return {};
    // The crafting grid is local to the player. Only describe its shape.
    if(machinesEnabled && types::base(block.getTypeName())=="crafting_table"){
        Preview p{t,false,{}};
        p.machine=machines::workbench();
        return p;
    }
    if(auto status=publicStatus<false>(nullptr,region,t,pos,actor,progress,&block))return status;
    if(machinesEnabled)if(auto info=machines::read<false>(region,pos,actor,&block);!info.summary.empty()){
        Preview p{t,false,{}};
        p.machine=std::move(info);
        p.extra.signal=p.machine.power.value;
        return p;
    }
    if(!progress || actor)return {};
    auto const& id=block.getTypeName();
    auto plantKey=types::key(id);
    if(plantKey=="reeds" || plantKey=="bamboo" || plantKey=="kelp"){
        int floor=region.getMinHeight(),ceiling=region.getMaxHeight();
        auto position=[&](int dy){return BlockPos{t.x,t.y+dy,t.z};};
        auto name=[&](int dy)->std::string_view{
            if(t.y+dy<floor || t.y+dy>=ceiling)return {};
            return region.getBlock(position(dy)).getTypeName();
        };
        auto state=[&](int dy,std::string_view field){
            auto tags=blockStates(dy?region.getBlock(position(dy)):block);
            return tags?tagNumber(*tags,field,-1):-1;
        };
        auto terminal=[&](int dy){
            auto top=position(dy);
            auto const& type=region.getBlock(top).getBlockType();
            return !type.canBeFertilized(region,top,region.getBlock(position(dy+1)));
        };
        auto value=columnStatus(id,name,state,terminal);
        if(!value)return {};
        Preview result{t,false,{}};
        result.info=value;
        return result;
    }
    auto plant=plantStatus(id,[&](std::string_view field){
        auto states=blockStates(block);
        if(!states)return -1;
        if(field=="age" && plantKey=="cactus"){
            // Only the top segment accumulates the age for the next one.
            for(int dy=1;dy<=2;++dy){
                auto const& next=region.getBlock(BlockPos{t.x,t.y+dy,t.z});
                if(next.getTypeName()!=id)break;
                if(!(states=blockStates(next)))return -1;
            }
        }
        if(field=="growth" && types::base(id)=="pitcher_crop" && tagNumber(*states,"upper_block_bit")){
            auto const& base=region.getBlock(BlockPos{t.x,t.y-1,t.z});
            if(base.getTypeName()!=id || !(states=blockStates(base)))return -1;
        }
        return tagNumber(*states,field,-1);
    });
    if(!plant)return {};
    Preview card{t,false,{}};
    card.info=plantKey=="pumpkin_stem"?pumpkinEstimate(region,pos,plant->level):*plant;
    return card;
}
#endif
inline std::optional<BlockInfo> animalData(Actor& actor,bool owning){
    if(actor.isPlayer() || !actor.isInWorld() || !actor.isAlive() || speciesName(actor.getTypeName()).empty())return {};
    bool baby=actor.isBaby() || types::base(actor.getTypeName())=="tadpole";
    // The client-side component may be initialized with a species default,
    // even for a nearly grown animal. Read ticks only on the owning thread.
    if(baby && owning)if(auto age=actor.getEntityContext().tryGetComponent<AgeableComponent>())
        return animalStage(true,age->mAge,age->mGrowthPaused);
    return animalStage(baby);
}
// A dedicated server must explicitly confirm the live channel before
// requesting extra fields. Existing clients keep their original payload.
#ifdef LL_PLAT_C
inline constexpr bool defaultMachineRead=true;
#else
inline constexpr bool defaultMachineRead=false;
#endif
inline std::optional<Preview> inspectBlock(Level& level, BlockSource& region, Target const& target,Player const* viewer,bool info=true,bool machinesEnabled=defaultMachineRead,DetailRead details={},bool* siteCandidate=nullptr) {
    if(entityTarget(target)) return {};
    BlockPos pos{target.x,target.y,target.z};
    if(!region.getChunkAt(pos))return {};
    auto const& block=region.getBlock(pos);
    // Use the same block snapshot for classification and machine state.
    // Only real POI candidates need a second, validated lookup after reading slots.
    if(siteCandidate){
        auto id=types::base(block.getTypeName());
        *siteCandidate=village::bed(id) || village::work(id);
    }
    auto const* actor=loadedActor(region,pos,block);
    if(info)if(auto card=publicStatus<true>(&level,region,target,pos,actor,true,&block))return card;
    if (!actor || !supported(actor->getType())) {
        if(machinesEnabled)if(auto status=machines::read<true>(region,pos,actor,&block);!status.summary.empty()){
            Preview p{target,false,{}};
            p.machine=std::move(status);
            p.extra.signal=p.machine.power.value;
            return p;
        }
        return {};
    }
    using Type=BlockActorType;
    if(actor->getType()==Type::ItemFrame || actor->getType()==Type::GlowItemFrame) {
        auto const& frame=static_cast<ItemFrameBlockActor const&>(*actor);
        auto slot=worldSlot(level,frame.mItem.get());
        if(!slot.count) return {};
        return Preview{target,false,{std::move(slot)}};
    }
    if(actor->getType()==Type::Campfire) {
        Preview p{target,false,{}};
        for(auto const& item:static_cast<CampfireBlockActor const&>(*actor).mCookingItem)
            p.slots.push_back(worldSlot(level,item.get()));
        return p;
    }
    if(actor->getType()==Type::FlowerPot) {
        auto plant=static_cast<FlowerPotBlockActor const&>(*actor).mPlant;
        Preview p{target,false,std::vector<Slot>(1)};
        if(plant && validId(plant->getTypeName())) p.slots[0]={std::string(plant->getTypeName()),1};
        return p;
    }
    BlockActor const* other=nullptr;
    std::optional<Target> mate;
    auto const* selectedChest=actor->getType()==BlockActorType::Chest?actor:nullptr;
    BlockActor const* selectedPartner=nullptr;
    bool lead=false;
    if (selectedChest) {
        auto chest=static_cast<ChestBlockActor const*>(actor);
        if (chest->mLargeChestPaired) {
            lead=chest->mPairLead;
            auto pair=livePartner(region,*chest);
            if (!pair) return {};
            selectedPartner=other=pair;
            auto const& there=pair->getPosition();
            mate=Target{target.dim,there.x,there.y,there.z};
            if (!pairDirection(target,*mate)) return {};
            if (!lead) std::swap(actor,other);
        }
    }
    auto currentChest=[&]{return sameChestRead(region,target,selectedChest,selectedPartner,mate,lead);};
    if(selectedChest && !currentChest())return {};
    Container const* first=nullptr;
    if(actor->getType()==Type::EnderChest) {
        if(!viewer) return {};
        auto own=viewer->getEnderChestContainer();
        if(own) first=&*own;
    } else first=inventory(*actor);
    if (!first) return {};
    int n=first->getContainerSize();
    Container const* second=nullptr;
    if (other && n==27) {
        if(!currentChest())return {};
        second=inventory(*other);
        if (!second || second->getContainerSize()!=27) return {};
        n+=27;
    }
    if (n<=0 || n>int(maxSlots) || (other && n!=54)) return {};
    if(selectedChest && (n!=(mate?54:27) || !currentChest()))return {};
    Preview p{target, pendingLoot(*actor) || (other && pendingLoot(*other)), {}};
    p.slots.resize(n);
#ifdef LL_PLAT_S
    if(auto* trace=readperf::Span::current)trace->crafter=actor->getType()==Type::Crafter;
    readperf::mark(readperf::Machine);
#endif
    if(machinesEnabled && !p.pendingLoot){
        p.machine=machines::read<true>(region,pos,actor,&block);
        p.extra.signal=p.machine.power.value;
    }
    if (n==54) p.mate=mate;
    if (n==3 && (actor->getType()==Type::Furnace || actor->getType()==Type::BlastFurnace ||
                 actor->getType()==Type::Smoker)) {
        auto const& f=static_cast<FurnaceBlockActor const&>(*actor);
        p.furnace=furnaceState(f.mLitTime,f.mLitDuration,f.mCookingProgress,f.mBurnInterval);
    }
    if (p.pendingLoot) {
        if(selectedChest && !currentChest())return {};
        return p;
    }
#ifdef LL_PLAT_S
    readperf::mark(readperf::Slots);
#endif
    auto copySlot=[&](int i){
        ItemStack const& s=(second && i>=27) ? second->getItem(i-27) : first->getItem(i);
        if(details.slot==DetailRead::counts){
            if(s.mItem && s.mCount && !s.isNull()){
                p.slots[i].id=s.getTypeName();
                p.slots[i].count=s.mCount;
            }
        }else p.slots[i]=worldSlot(level,s,details.wants(i));
    };
    if(selectedChest){
        auto valid=[&]{
            return currentChest() && inventory(*actor)==first && first->getContainerSize()==(second?27:n) &&
                   (!second || (inventory(*other)==second && second->getContainerSize()==27));
        };
        auto resolved=[&](int i){
            // Area scans read counts only and never resolve nested containers.
            return details.wants(i) && !p.slots[i].deferred && nestedLimit(p.slots[i].id);
        };
        if(!readChestRows(n,valid,copySlot,resolved))return {};
        return p;
    }
    for (int i=0;i<n;++i)copySlot(i);
    if (actor->getType()==Type::Shelf && std::none_of(p.slots.begin(),p.slots.end(),
        [](Slot const& s){return s.count!=0;})) return {};
    return p;
}
inline std::optional<Preview> inspect(Player& viewer, Target const& target,bool info=true,bool machinesEnabled=defaultMachineRead,bool villageCap=false,DetailRead details={}) {
    if (target.dim!=int(viewer.getDimensionId())) return {};
    auto& level=viewer.getLevel();
    auto& region=viewer.getDimensionBlockSource();
    if(entityTarget(target))return inspectActor(level,target,&viewer,machinesEnabled,villageCap?&region:nullptr,details);
    bool site=false;
    auto result=inspectBlock(level,region,target,&viewer,info,machinesEnabled,details,villageCap?&site:nullptr);
    if(site && (!result || (!result->mate && !result->pendingLoot))){
#ifdef LL_PLAT_S
        readperf::mark(readperf::Village);
#endif
        if(auto r=village::lookupSite(level,region,{target.x,target.y,target.z})){
            if(!result)result.emplace(Preview{target,false,{}});
            result->resident=r;
        }
    }
    return result;
}
} // namespace peek
