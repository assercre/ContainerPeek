#pragma once
#include "ReadVillage.h"
#include <mc/entity/components/TimerComponent.h>

namespace peek {
inline std::optional<village::Info> mobChange(Actor& actor,bool owning){
    auto id=types::base(actor.getTypeName());
    if(!village::canConvert(id) || !actor.isAlive() || !actor.isInWorld())return {};
    bool water=id=="zombie" || id=="husk";
    bool converting=actor.getStatusFlag(ActorFlags::Converting);
    bool shaking=water && actor.getStatusFlag(ActorFlags::Shaking);
    if(owning){
        auto& ctx=actor.getEntityContext();
        if(water){
            if(auto change=ctx.tryGetComponent<TransformationComponent>()){
                int ticks=change->mDelayTicks;
                if(ticks>0 && ticks<=300)
                    return village::Info{village::phase(id,false),village::unknown,village::secondsLeft(ticks)};
            }
            // A restored or rolled-over soak timer must not hide a live
            // conversion when its delay component is temporarily absent.
            if(converting || (shaking && actor.isInWater()))
                return village::Info{village::phase(id,false)};
        }
        if(auto timer=ctx.tryGetComponent<TimerComponent>()){
            auto now=actor.getLevel().getCurrentTick().tickID;
            if(timer->mMinTime==timer->mMaxTime && timer->mStartTime==timer->mTime && timer->mTimeStamp){
                if(auto exact=village::timedPhase(id,now,timer->mTimeStamp,timer->mTime,
                                                 timer->mHasExecuted,timer->mLooping)){
                    if(!water || village::soaking(exact->state))return exact;
                    // Vanilla rolls the timestamp forward by 600 on execution.
                    // Bridge the handoff only, never replay 15 s indefinitely.
                    uint64_t end=timer->mTimeStamp;
                    if(end>now && timer->mHasExecuted && end>=600)end-=600;
                    if(end<=now && now-end<=2)return exact;
                }
            }
            // A restored one-shot timer can keep only the remaining ticks in
            // mTime. Accept a bounded deadline for a confirmed submerged mob.
            if(water && actor.isInWater() &&
               !timer->mLooping && !timer->mHasExecuted && timer->mTimeStamp>now &&
               timer->mTimeStamp-now<=600 && (timer->mTime==600 || timer->mStartTime==600 ||
                    (timer->mMinTime==600 && timer->mMaxTime==600))){
                return village::Info{village::phase(id,true),village::unknown,
                    village::secondsLeft(int(timer->mTimeStamp-now))};
            }
        }
    }
    if(converting)return village::Info{village::phase(id,false)};
    // A replicated flag identifies the phase only. WaterClock handles
    // separately labelled estimates on the client, outside the wire format.
    if(water && actor.isInWater())
        return village::Info{village::phase(id,!shaking)};
    return {};
}
inline std::optional<Health> mobHealth(Actor const& actor){
    if(actor.isPlayer() || !actor.isInWorld() || !actor.hasCategory(ActorCategory::Mob) ||
       types::base(actor.getTypeName())=="armor_stand")return {};
    Health hp{ActorAttribute::getHealth(actor.getEntityContext()),actor.getMaxHealth()};
    if(!hp.valid())return {};
    return hp;
}
inline void attachHealth(std::optional<Preview>& data,Actor const& actor,Target target){
    if(data && data->pendingLoot)return;
    if(auto hp=mobHealth(actor)){
        if(!data)data=Preview{target,false,{}};
        data->health=*hp;
    }
}
} // namespace peek
