#pragma once
#include "Presentation.h"
#include "Sight.h"

namespace peek {
// A confirmed second double chest may be visible before its inventory arrives.
// Carry only the destination coordinates. Neither items nor world pointers live here.
struct ChestHandoff {
    enum class Step { Normal, Waiting, Retire };
    std::optional<Target> first,second;
    template<class Lookup>
    Step update(Preview const* previous,PanelMotion const& motion,Clock::time_point now,
                float w,float h,Sight const& sight,std::optional<Target> direct,Lookup&& lookup){
        if(!first){
            if(!previous || previous->slots.size()!=54 || !previous->mate || !direct ||
               direct==previous->target || direct==previous->mate)return Step::Normal;
        }
        auto stop=[&]{*this={};return Step::Retire;};
        if(!motion.shown.w || motion.width!=w || motion.height!=h || !motion.lastBlock ||
           motion.lastBlock->dim!=sight.dim || now<motion.seen)return stop();
        // A gap over the destination seam must not bring back the previous icons.
        if(!direct && (sight.direct || !first || !second ||
           (!seamHit(sight,*first,*second) && now-motion.seen>=std::chrono::milliseconds(75))))return stop();
        auto hit=direct?*direct:*first;
        auto [chest,mate]=lookup(hit);
        if(!chest)return first?stop():Step::Normal;
        // Use an acquisition deadline independent of the cosmetic close animation.
        // Never renew it for another render, another half or a rapid sweep.
        if(!mate || !pairDirection(hit,*mate) || now-motion.seen>=std::chrono::milliseconds(200))return stop();
        if(first && (first==hit || second==hit) && first!=mate && second!=mate)return stop();
        first=hit;second=mate;
        return Step::Waiting;
    }
};
} // namespace peek
