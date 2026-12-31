#pragma once
#include "ChestReturn.h"

namespace peek {
// For the first frame after looking away from a non-chest, the last
// rendered body ray can be empty. Remember only the decoder sequence and
// verify the new direct hit on the next HUD pass. No inventory/history here.
struct ChestLanding {
    int64_t player{};
    int dim{};
    Clock::time_point frame{};
    void arm(bool enabled,int64_t id,int dimension,Clock::time_point now){
        *this=enabled?ChestLanding{id,dimension,now}:ChestLanding{};
    }
    ChestArrival observe(Preview const& p,Preview const* previous,uint32_t revision,
                         uint32_t seq,Clock::time_point now)const{
        if(!player || dim!=p.target.dim || now<frame || now-frame>=std::chrono::milliseconds(100) ||
           !revision || !seq || !ChestArrival::pair(p))return {};
        // Never promote a pair rebuilt around the prior single chest, or
        // work around the stricter double-to-double arrival rules.
        if(previous && (previous->mate || previous->pendingLoot || previous->slots.size()==54 ||
           previous->target.dim!=dim || previous->target==p.target || previous->target==p.mate))return {};
        return {revision,seq,player,p.target,*p.mate,now};
    }
};
// One request for a sustained miss, independent of the diagnostics toggle.
// Normal packets, invalidations and target changes cancel the pending wait.
// Delay the world lookup until the timeout, never poll blocks under the lock.
struct ChestRecovery {
    std::optional<Target> target,other;
    Clock::time_point since{},changed{},next{},probe{};
    bool tried=false;
    void begin(std::optional<Target> aim,Clock::time_point now){
        // Preserve the global retry cooldown across changes of target.
        target=aim;other.reset();since=changed=now;probe={};tried=false;
    }
    template<class Lookup>
    bool due(std::optional<Target> aim,Clock::time_point now,Lookup&& mateAt){
        if(!aim || !target || now<changed ||
           (aim!=target && aim!=other && (tried || !pairDirection(*target,*aim)))){
            begin(aim,now);
            return false;
        }
        // Adjacent hits can be two halves OR two different boxes. Keep at
        // most the last two positions and verify the link at the deadline.
        if(aim!=target){
            if(other && other!=aim)since=changed;
            other=target;target=aim;changed=now;
        }
        constexpr auto delay=std::chrono::milliseconds(220);
        if(tried || now<next || now<probe || now-since<delay)return false;
        auto mate=mateAt(*aim);
        if(!mate || !pairDirection(*aim,*mate)){
            // A chunk or the partner can still be loading. A failed local
            // lookup does not spend the one network retry.
            probe=now+std::chrono::milliseconds(200);
            return false;
        }
        if(other && other!=mate){
            since=changed;other.reset();
            if(now-since<delay)return false;
        }
        other=mate;tried=true;
        next=now+std::chrono::seconds(2);
        return true;
    }
};
}
