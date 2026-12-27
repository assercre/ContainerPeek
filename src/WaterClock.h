#pragma once
#include "Preview.h"

namespace peek::village {
// Render-thread fallback for a visible water phase without a replicated timer.
// Store no actor pointers. Target includes both the dimension and full runtime ID.
class WaterClock {
    struct Entry {
        Target key{};
        State state{};
        uint64_t seen{};
        int ticks{};
    };
    std::array<Entry,16> entries{};
    uint64_t lastTick{};
public:
    void cancel(Target target){
        for(auto& e:entries)if(e.key==target){e={};break;}
    }
    std::optional<Info> sample(Target target,uint64_t tick,std::optional<Info> const& current){
        if(tick<lastTick)entries={};
        lastTick=tick;
        if(!entityTarget(target) || !runtimeId(target))return {};
        if(!current || !waterPhase(current->state)){
            cancel(target);
            return {};
        }
        auto* slot=&entries.front();
        for(auto& candidate:entries){
            if(candidate.key==target){slot=&candidate;break;}
            if(!entityTarget(candidate.key) || candidate.seen<slot->seen)slot=&candidate;
        }
        auto& e=*slot;
        auto phase=current->state;
        // A long gap may hide an exit and re-entry. Only an observed flag
        // change starts the second phase, even when the estimate runs out.
        if(e.key!=target || e.state!=phase || tick-e.seen>100)
            e={target,phase,tick,duration(phase)*20};
        auto elapsed=int(tick-e.seen);
        e.seen=tick;
        if(current->seconds){
            e.ticks=current->seconds*20;
            return {}; // Keep the original authoritative HUD reading.
        }
        e.ticks=std::max(0,e.ticks-elapsed);
        auto display=*current;
        display.seconds=secondsLeft(e.ticks);
        display.estimated=true;
        return display;
    }
};
} // namespace peek::village
