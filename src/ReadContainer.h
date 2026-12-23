#pragma once
#include "Sdk.h"
#include "Preview.h"
#include "Sight.h"
#include <mc/world/level/block/actor/FurnaceBlockActor.h>
#include <mc/world/level/block/actor/CampfireBlockActor.h>
#include <mc/world/level/block/actor/FlowerPotBlockActor.h>
#include <mc/world/level/block/actor/DecoratedPotBlockActor.h>
#include <mc/world/level/block/actor/BrushableBlockActor.h>
#include <mc/world/level/block/Block.h>
#include <mc/world/inventory/EnderChestContainer.h>
#include <mc/world/containers/FullContainerName.h>
#include <mc/world/containers/IContainerRegistryAccess.h>
#include <mc/entity/components_json_legacy/ContainerComponent.h>
#include <mc/legacy/ActorRuntimeID.h>
#include <mc/world/level/block/actor/ItemFrameBlockActor.h>
#ifdef LL_PLAT_C
#include <mc/world/level/block/actor/ShelfBlockActor.h>
#endif
#include <mc/world/item/Item.h>
#include <mc/deps/nbt/CompoundTagVariant.h>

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
inline std::optional<Target> chestMate(BlockSource const& region,Target t) {
    auto a=region.getBlockEntity(BlockPos{t.x,t.y,t.z});
    if (!a || a->getType()!=BlockActorType::Chest) return {};
    auto chest=static_cast<ChestBlockActor const*>(a);
    if (!chest->mLargeChestPaired) return {};
    auto const& pos=chest->mLargeChestPairedPosition.get();
    if (region.getBlockEntity(pos)!=chest->mLargeChestPaired) return {};
    return Target{t.dim,pos.x,pos.y,pos.z};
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
inline void readDisplay(ItemStackBase const& s,Slot& out) {
    if (s.mItem && s.isDamageableItem()) {
        out.maximum=uint16_t(std::max(0,int(s.mItem->getMaxDamage())));
        out.damage=uint16_t(std::clamp(int(s.getDamageValue()),0,int(out.maximum)));
    }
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
    int limit=int(nestedLimit(out.id));
    if (!limit) return;
    uint64_t occupied=0;
    int ordinal=0;
    auto add=[&](CompoundTag const& item) {
        int index=tagNumber(item,"Slot",ordinal++), count=tagNumber(item,"Count");
        auto name=tagText(item,"Name",maxName);
        if (index<0 || index>=limit || (occupied&(1ull<<index)) || count<=0 || count>255 || !validId(name)) return;
        occupied|=1ull<<index;
        auto meta=item.mTags.find("tag");
        bool glow=meta!=item.mTags.end() && meta->second.hold(Tag::Compound)
            && meta->second.get<CompoundTag>().contains("ench");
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
    auto const* actor=region.getBlockEntity(BlockPos{target.x,target.y,target.z});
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
// Resolve only the reference on an actual item in the owning world. Never
// create a container, flatten a live stack or send its ID to another client.
inline Slot worldSlot(Level& level,ItemStackBase const& stack) {
    auto slot=displaySlot(stack);
    if (!isBundle(slot.id) || !stack.mUserData) return slot;
    auto const& tags=stack.mUserData->mTags;
    auto it=tags.find("bundle_id");
    if (it==tags.end() || !it->second.is_number_integer()) return slot;
    FullContainerName name{};
    name.mName=ContainerEnumName::DynamicContainer;
    name.mDynamicId.get()=uint32_t(int(it->second));
    auto registry=level.getContainerRegistryAccess();
    auto storage=registry->getBackingContainer(name);
    if (!storage) return slot;
    auto const& data=static_cast<Container const&>(*storage);
    int count=std::clamp(data.getContainerSize(),0,64);
    std::vector<StoredItem> found;
    for(int i=0;i<count;++i) {
        auto const& item=data.getItem(i);
        if (!item.mItem || !item.mCount || item.isNull()) continue;
        auto id=item.getTypeName();
        if (validId(id)) found.push_back({uint8_t(found.size()),std::move(id),item.mCount,item.getAuxValue(),item.isEnchanted()});
    }
    if(!found.empty()) slot.contents=std::move(found);
    return slot;
}
inline std::optional<Preview> inspectActor(Level& level,Target target,Player const* viewer) {
    auto actor=level.getRuntimeEntity(ActorRuntimeID{runtimeId(target)},false);
    if (!actor || actor->isPlayer() || int(actor->getDimensionId())!=target.dim || !actor->isInWorld()) return {};
    auto type=std::string_view(actor->getTypeName());
    if (type.starts_with("minecraft:")) type.remove_prefix(10);
    Preview p{target,false,{}};
    if(type=="armor_stand") {
        using Armor=SharedTypes::Legacy::ArmorSlot;
        for(auto pos:{Armor::Head,Armor::Torso,Armor::Legs,Armor::Feet})
            p.slots.push_back(worldSlot(level,actor->getArmor(pos)));
        p.slots.push_back(worldSlot(level,actor->getCarriedItem()));
        p.slots.push_back(worldSlot(level,actor->getOffhandSlot()));
        return p;
    }
    auto component=actor->getEntityContext().tryGetComponent<ContainerComponent>();
    if(!component || component->mPrivate ||
       (component->mRestrictToOwner && (!viewer || actor->getOwnerId().rawID!=viewer->getOrCreateUniqueID().rawID))) return {};
    auto const& data=static_cast<Container const&>(component->mContainer.get());
    int n=data.getContainerSize();
    if(n<=0 || n>int(maxSlots)) return {};
    p.slots.resize(n);
    p.pendingLoot=!component->mLootTable->empty();
    if(!p.pendingLoot) for(int i=0;i<n;++i) p.slots[i]=worldSlot(level,data.getItem(i));
    return p;
}
// Called only on the owning world's tick thread. No open, loot generation,
// inventory transaction, or mutable reference to a slot is needed.
inline std::optional<Preview> inspectBlock(Level& level, BlockSource const& region, Target const& target,Player const* viewer) {
    if(entityTarget(target)) return {};
    auto actor=region.getBlockEntity(BlockPos{target.x,target.y,target.z});
    if (!actor || !supported(actor->getType())) return {};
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
    if (actor->getType()==BlockActorType::Chest) {
        auto chest=static_cast<ChestBlockActor const*>(actor);
        if (chest->mLargeChestPaired) {
            auto pair=region.getBlockEntity(chest->mLargeChestPairedPosition.get());
            if (!pair || pair!=chest->mLargeChestPaired || pair->getType()!=BlockActorType::Chest) return {};
            other=pair;
            auto const& pos=chest->mLargeChestPairedPosition.get();
            mate=Target{target.dim,pos.x,pos.y,pos.z};
            if (!pairDirection(target,*mate)) return {};
            if (!chest->mPairLead) std::swap(actor,other);
        }
    }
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
        second=inventory(*other);
        if (!second || second->getContainerSize()!=27) return {};
        n+=27;
    }
    if (n<=0 || n>int(maxSlots)) return {};
    Preview p{target, pendingLoot(*actor) || (other && pendingLoot(*other)), {}};
    p.slots.resize(n);
    if (n==54) p.mate=mate;
    if (n==3 && (actor->getType()==Type::Furnace || actor->getType()==Type::BlastFurnace ||
                 actor->getType()==Type::Smoker)) {
        auto const& f=static_cast<FurnaceBlockActor const&>(*actor);
        p.furnace=furnaceState(f.mLitTime,f.mLitDuration,f.mCookingProgress,f.mBurnInterval);
    }
    if (p.pendingLoot) return p;
    for (int i=0;i<n;++i) {
        ItemStack const& s=(second && i>=27) ? second->getItem(i-27) : first->getItem(i);
        p.slots[i]=worldSlot(level,s);
    }
    if (actor->getType()==Type::Shelf && std::none_of(p.slots.begin(),p.slots.end(),
        [](Slot const& s){return s.count!=0;})) return {};
    return p;
}
inline std::optional<Preview> inspect(Player& viewer, Target const& target) {
    if (target.dim!=int(viewer.getDimensionId())) return {};
    auto& level=viewer.getLevel();
    if(entityTarget(target)) return inspectActor(level,target,&viewer);
    return inspectBlock(level,viewer.getDimensionBlockSource(),target,&viewer);
}
} // namespace peek
