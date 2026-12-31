#pragma once
#include "MobDetails.h"
#ifndef PEEK_MOB_DETAIL_TEST
#include <mc/world/attribute/AttributeInstance.h>
#include <mc/world/attribute/AttributeInstanceConstRef.h>
#include <mc/world/attribute/SharedAttributes.h>
#endif

namespace peek::livestock {
inline Wear gearWear(ItemStackBase const& stack){
    if(!stack.mItem || !stack.mCount || stack.isNull() || !stack.isDamageableItem())return {};
    if(stack.mUserData && tagNumber(*stack.mUserData,"Unbreakable"))return {};
    int total=int(stack.mItem->getMaxDamage()),used=int(stack.getDamageValue());
    if(total<=0 || total>65535 || used<0 || used>total)return {};
    return {total-used,total};
}
inline Details readDetails(Actor const& a,Actor const& viewer,std::string_view id,int flags,bool tame){
    using T=extra::Tools;
    Details out;
    if(flags&T::Conditions)out.condition=conditionFor(id);
    if((flags&T::Taming) && canTame(id)){
        bool own=tame && viewer.hasUniqueID() && a.getOwnerId().rawID==viewer.getOrCreateUniqueID().rawID;
        out.taming=!tame?"未驯服":own?"由你驯服":"已驯服";
        out.sitting=tame && a.getStatusFlag(ActorFlags::Sitting);
    }
    if(flags&T::Cooldowns)out.dash=a.getStatusFlag(ActorFlags::HasDashCooldown);
    if(flags&T::Attributes){
        // Query registered attributes only. A missing entry may point at an
        // invalid sentinel and must never be presented as zero.
        auto read=[&](auto const& key){
            auto ref=a.getAttribute(key);
            auto const* value=ref.mPtr;
            if(!value || value->mAttribute!=&key)return -1;
            return toMilli(value->mCurrentValue);
        };
        out.stats[0]=read(SharedAttributes::MOVEMENT_SPEED());
        out.stats[1]=read(SharedAttributes::ATTACK_DAMAGE());
        if(id=="horse" || id=="donkey" || id=="mule" || id=="skeleton_horse" || id=="zombie_horse")
            out.stats[2]=read(SharedAttributes::JUMP_STRENGTH());
    }
    if((flags&T::Wear) && extra::handUser(id)){
        using Slot=SharedTypes::Legacy::ArmorSlot;
        out.wear={gearWear(a.getCarriedItem()),gearWear(a.getOffhandSlot()),gearWear(a.getArmor(Slot::Head)),
                  gearWear(a.getArmor(Slot::Torso)),gearWear(a.getArmor(Slot::Legs)),gearWear(a.getArmor(Slot::Feet))};
    }
    return out;
}
} // namespace peek::livestock
