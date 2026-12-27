#pragma once
#include "MobFacts.h"
#include "HeartBond.h"
#include <mc/entity/components_json_legacy/HomeComponent.h>
#include <mc/world/level/block/actor/CreakingHeartBlockActor.h>
#include <mc/entity/components/PersistentComponent.h>
#include <mc/entity/components_json_legacy/DespawnComponent.h>
#include <mc/entity/components_json_legacy/InstantDespawnComponent.h>
#include <mc/world/level/biome/Biome.h>
#include <mc/world/effect/MobEffectInstance.h>
#include <mc/world/actor/animal/Allay.h>
#include <mc/world/actor/state/PropertyComponent.h>
#include <mc/world/actor/state/PropertyContainer.h>
#include <mc/deps/core/string/HashedString.h>
#include <mc/entity/components_json_legacy/EconomyTradeableComponent.h>
#include <mc/world/item/trading/MerchantRecipe.h>
#include <mc/world/item/trading/MerchantRecipeList.h>
#include <charconv>

namespace peek::livestock {
inline Lead leashOf(Actor const& a){
    if(!a.isLeashed() && !a.getStatusFlag(ActorFlags::Leashed))return Lead::Loose;
    auto* holder=a.getLevel().fetchEntity(a.getLeashHolder(),false);
    if(!holder || !holder->isInWorld() || holder->getDimensionId()!=a.getDimensionId())return Lead::Unknown;
    return types::base(holder->getTypeName())=="wandering_trader"?Lead::Trader:Lead::Other;
}
// Only the owning simulation reads the heart's saved entity reference.
inline heart::Bond readHeart(Level& level,BlockSource& region,BlockPos pos,int dim){
    auto tile=region.getBlockEntity(pos);
    if(!tile || tileType(*tile)!=BlockActorType::CreakingHeart)return {heart::State::Unknown};
    auto const& uid=static_cast<CreakingHeartBlockActor const*>(tile)->mSpawnedCreakingID.get();
    if(uid==ActorUniqueID::INVALID_ID() || uid.rawID==0)return {heart::State::Empty};
    auto* a=level.fetchEntity(uid,false);
    if(!a || !a->getEntityContext().tryGetComponent<ActorUniqueIDComponent>() || a->getOrCreateUniqueID()!=uid)return {heart::State::Missing};
    uint64_t rid=a->getRuntimeID().rawID;
    if(!heart::matches(a,dim,rid))return {heart::State::Missing};
    auto home=a->getEntityContext().tryGetComponent<HomeComponent>();
    if(!home || int(home->mDimensionId.get())!=dim || home->mHomePos.get()!=pos)return {heart::State::Missing};
    return {heart::State::Linked,rid};
}
inline void ownerFacts(Actor& a,std::string_view id,ExtraData& out){
    auto& ctx=a.getEntityContext();
    out.add(26,std::string(persistence(ctx.hasComponent<PersistentComponent>(),
        ctx.hasComponent<DespawnComponent>(),ctx.hasComponent<InstantDespawnComponent>())));
    // Only accept a two-way owner link. No radius scan or nearest-heart guess.
    if(id=="creaking" && a.getEntityContext().tryGetComponent<ActorUniqueIDComponent>()){
        auto& world=a.getDimensionBlockSource();
        auto home=ctx.tryGetComponent<HomeComponent>();
        if(!home)out.add(26,"未绑定树心"); // only the heart-spawned variant owns a home
        else if(int(home->mDimensionId.get())==int(a.getDimensionId())){
            auto pos=home->mHomePos.get();
            if(world.getChunkAt(pos)){
                auto tile=world.getBlockEntity(pos);
                if(tile && tileType(*tile)==BlockActorType::CreakingHeart &&
                   static_cast<CreakingHeartBlockActor const*>(tile)->mSpawnedCreakingID->rawID==a.getOrCreateUniqueID().rawID)
                    out.mark(22,pos.x,pos.y,pos.z,0xffad45);
            }
        }
    }
    if(id=="wandering_trader"){
        static HashedString const expired{"wandering_trader_despawning"};
        if(a.hasFamily(expired))out.add(26,"商人计时到期");
        else if(auto c=ctx.tryGetComponent<EconomyTradeableComponent>();c && c->mOffers.get()){
            // Never generate offers just to answer a preview.
            auto const& list=c->mOffers.get()->mRecipeList.get();
            if(!list.empty() && list.size()<=96 && std::all_of(list.begin(),list.end(),[](auto const& r){
                return r.mMaxUses>0 && r.mUses>=r.mMaxUses;
            }))out.add(26,"商品已售罄");
        }
    }else if(id=="trader_llama"){
        auto leash=leashOf(a);
        if(leash!=Lead::Unknown)out.add(26,leash==Lead::Trader?"商人牵引中":leash==Lead::Other?"其他牵引":"已脱绳");
    }
    // The allay's generic three-second pickup timer is unrelated to duplication.
    if(id=="allay" && a.getEntityTypeId()==ActorType::Allay){
        auto end=static_cast<Allay const&>(a).mDuplicationCooldownCompleteTick->tickID;
        int seconds=duplicateSeconds(end,a.getLevel().getCurrentTick().tickID);
        if(seconds>=0)out.add(26,"复制冷却 "+std::to_string(seconds));
    }else if(id=="copper_golem"){
        // Wax is not replicated. Never interpret its client default as evidence.
        static HashedString const key{"minecraft:is_waxed"};
        if(auto props=a.getEntityContext().tryGetComponent<PropertyComponent>())
            if(props->getPropertyType(key.getHash())==PropertyMetadata::ContainedType::BoolProperty)out.add(26,props->getBool(key.getHash())?"已涂蜡":"未涂蜡");
    }
}
#ifdef LL_PLAT_C
inline Facts observe(Actor const& a,std::string_view id,ExtraData const& extra,bool tame){
    Facts f;
    auto species=types::lookup(types::key(id,true));
    if(species<types::count && types::all[species].observationOnly){
        auto flag=[&](ActorFlags bit){return a.getStatusFlag(bit);};
        if(id=="creeper"){
            f.primary=flag(ActorFlags::Powered)?"闪电苦力怕":"普通苦力怕";
            if(flag(ActorFlags::Ignited))f.hint="已点燃";
        }else if(id=="skeleton_horse" || id=="zombie_horse" || id=="camel_husk")
            f.primary=flag(ActorFlags::Saddled)?"已装鞍":"未装鞍";
        else if(id=="bogged")f.primary=flag(ActorFlags::Sheared)?"已剪蘑菇":"未剪蘑菇";
        else if((id=="spider" || id=="cave_spider") && flag(ActorFlags::Wallclimbing))f.primary="正在攀爬";
        else if(flag(ActorFlags::Casting))f.primary="正在施法";
        else if(flag(ActorFlags::Charging))f.primary="正在蓄力";
        else if(flag(ActorFlags::Usingitem))f.primary="正在使用物品";
        else if(flag(ActorFlags::Onfire))f.primary="着火中";
        else if(flag(ActorFlags::Angry))f.primary="已激怒";
        else if(a.isInWater())f.primary="在水中";
        else if(flag(ActorFlags::Riding))f.primary="骑乘中";
        else if(id=="guardian" || id=="elder_guardian")f.primary="已离水";
        else f.primary=flag(ActorFlags::Moving)?"移动中":"静止中";
        return f;
    }
    if(waterMob(id))return aquatic(id,a.isInWater(),id=="pufferfish"?a.getVariant():0);
    if(id=="slime" || id=="magma_cube"){
        auto const& b=a.getAABB();
        return splitStage(b.max.x-b.min.x);
    }
    auto has=[&](std::string_view tag){
        return std::any_of(extra.lines.begin(),extra.lines.end(),[&](auto const& l){return l.id==26 && l.text==tag;});
    };
    if(id=="creaking"){
        Binding binding=has("未绑定树心")?Binding::Independent:Binding::Unknown;
        for(auto const& m:extra.marks)if(m.id==22){binding=Binding::Linked;break;}
        static HashedString const state{"minecraft:creaking_state"};
        bool crumbling=false;
        if(auto props=a.getEntityContext().tryGetComponent<PropertyComponent>()){
            if(auto s=props->tryGetString(state.getHash()))crumbling=s->getString()=="crumbling";
        }
        return creakingFacts(binding,!a.getNameTag().empty(),crumbling);
    }else if(id=="warden"){
        return wardenFacts(!a.getNameTag().empty(),a.getStatusFlag(ActorFlags::Digging),
            a.getStatusFlag(ActorFlags::Emerging),a.getStatusFlag(ActorFlags::Roaring),
            a.getStatusFlag(ActorFlags::Sniffing),a.getStatusFlag(ActorFlags::Angry));
    }else if(id=="wandering_trader"){
        return traderFacts(has("商人计时到期"),has("商品已售罄"));
    }else if(id=="trader_llama"){
        Lead lead=has("商人牵引中")?Lead::Trader:has("其他牵引")?Lead::Other:has("已脱绳")?Lead::Loose:Lead::Unknown;
        if(lead==Lead::Unknown && (a.isLeashed() || a.getStatusFlag(ActorFlags::Leashed)))lead=leashOf(a);
        f.retention=llamaRetention(lead,has("远离后可能刷掉")?"远离后可能刷掉":"");
    }else if(id=="sulfur_cube"){
        auto const& block=a.getCarriedItem();
        f.primary=block.isNull() || !block.mItem || !block.mCount?"体内没有方块":"体内方块";
    }else if(id=="strider"){
        f.hint=a.getStatusFlag(ActorFlags::Saddled)?"已装鞍":"未装鞍";
    }else if(id=="ocelot"){
        f.trusting=a.getStatusFlag(ActorFlags::Trusting) || tame;
    }else if(id=="turtle" || id=="frog"){
        f.egg=a.getStatusFlag(ActorFlags::IsPregnant);
        f.laying=a.getStatusFlag(ActorFlags::LayingEgg);
        if(id=="frog")f.hint=frogType(a.getVariant());
    }else if(id=="zombie_nautilus"){
        f.primary=tame?"已驯服":(a.getFirstPassenger()!=nullptr)?"先让骑手离开":"未驯服";
        f.hint=tame?"可装鞍和盔甲":"驯服用河豚或河豚桶";
    }else if(id=="parrot"){
        f.primary=!tame?"未驯服":a.getStatusFlag(ActorFlags::Sitting)?"已驯服 · 坐下":"已驯服";
        f.hint=parrotColor(a.getVariant());
    }else if(id=="bat"){
        f.primary=a.getStatusFlag(ActorFlags::Resting)?"倒挂休息":"飞行中";
    }else if(id=="snow_golem"){
        auto& region=a.getDimensionBlockSource();
        auto point=[](Vec3 const& pos){return BlockPos{int(std::floor(pos.x)),int(std::floor(pos.y)),int(std::floor(pos.z))};};
        auto feet=point(a.getPosition()),head=point(a.getHeadPos());
        if(!region.getChunkAt(feet) || !region.getChunkAt(head)){f.primary="区块未加载";return f;}
        bool immune=false;
        if(auto data=a.getEntityContext().tryGetComponent<MobEffectsComponent>())
            for(auto const& fx:data->mMobEffects.get())if(fx.mId==12 && fx.mDuration->mValue!=0){immune=true;break;}
        return snow(region.getBiome(feet).getTemperature(region,feet),immune,region.canSeeSky(head),a.isInWater(),a.isInWaterOrRain());
    }else if(id=="iron_golem")return iron(ActorAttribute::getHealth(a.getEntityContext()),a.getMaxHealth());
    else if(id=="copper_golem"){
        f.primary=oxidation({});
        static HashedString const key{"minecraft:oxidation_level"};
        if(auto props=a.getEntityContext().tryGetComponent<PropertyComponent>()){
            if(auto s=props->tryGetString(key.getHash()))f.primary=oxidation(s->getString());
        }
        f.hint="可用蜜脾防氧化";
        for(auto const& line:extra.lines)if(line.id==26){
            if(line.text=="已涂蜡")f.hint="已涂蜡";
            if(line.text=="未涂蜡")f.hint="未涂蜡";
        }
    }else if(id=="allay"){
        f.primary=a.getStatusFlag(ActorFlags::Dancing)?"跳舞中":"需要跟着唱片跳舞";
        f.hint="跳舞时喂紫水晶碎片";
        constexpr std::string_view prefix="复制冷却 ";
        for(auto const& line:extra.lines)if(line.id==26 && line.text.starts_with(prefix)){
            auto v=std::string_view(line.text).substr(prefix.size());
            int n=-1;
            auto r=std::from_chars(v.data(),v.data()+v.size(),n);
            if(r.ec==std::errc{} && r.ptr==v.data()+v.size() && n>=0 && n<=3600)f.remaining=n;
        }
        if(!f.remaining && a.getStatusFlag(ActorFlags::Dancing))f.primary="可以复制";
    }
    return f;
}
#endif
}
