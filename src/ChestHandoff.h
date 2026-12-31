#pragma once
#include "Presentation.h"
#include "Sight.h"

namespace peek {
// A confirmed second double chest may be visible before its inventory arrives.
// Carry only the destination coordinates. Neither items nor world pointers live here.
struct ChestLatency {
    std::optional<Target> pending;
    Clock::time_point since{};
    Clock::time_point retryAt{};
    int estimate=175;
    int recentDelay=0;
    // A first packet can already be obsolete. Ask for a fresh revision even
    // without a bound snapshot, but never once per frame on an unloaded chunk.
    bool retry(Clock::time_point now){
        if(now<retryAt)return false;
        retryAt=now+std::chrono::milliseconds(350);
        return true;
    }
    // Only a different acquisition teaches the budget. Repeated renders and
    // old responses cannot extend a live handoff or bring its slots back.
    void observe(std::optional<Target> t,Preview const* ready,Clock::time_point now){
        if(!t){pending.reset();return;}
        if(ready && (ready->target==*t || ready->mate==t)){
            if(ready->mate && ready->slots.size()==54 && pending && (ready->target==*pending || ready->mate==pending) &&
               now>since && now-since<std::chrono::seconds(2)){
                int ms=int(std::chrono::duration_cast<std::chrono::milliseconds>(now-since).count());
                estimate=std::clamp((3*estimate+ms)/4,50,325);
                // A spike after a long run of fast replies can exceed twice
                // the moving average. Remember one tick of headroom, then
                // decay it only when another complete acquisition arrives.
                recentDelay=std::clamp(std::max(ms+50,recentDelay-50),0,650);
            }
            pending.reset();
        }else if(t!=pending){pending=t;since=now;}
    }
    int budget(bool server)const{return server?std::clamp(std::max(estimate*2,recentDelay),200,650):200;}
    // The first missing-inventory retry is due at 220 ms, often a frame
    // later at 30 FPS. Keep only the verified, non-interactive shell alive
    // for that round trip. No changes to item, receipt or pin deadlines.
    int shellBudget(bool server,bool activeStream)const{
        int normal=budget(server);
        return server && activeStream?std::max(normal,400):normal;
    }
};
struct ChestHandoff {
    enum class Step { Normal, Waiting, Retire };
    std::optional<Target> first,second;
    Clock::time_point lastHit{},waitingSince{};
    template<class Lookup>
    Step update(Preview const* previous,PanelMotion const& motion,Clock::time_point now,
                float w,float h,Sight const& sight,std::optional<Target> direct,Lookup&& lookup,int budgetMs=200){
        if(!first){
            if(!previous || previous->slots.size()!=54 || !previous->mate || !direct ||
               direct==previous->target || direct==previous->mate)return Step::Normal;
        }
        auto stop=[&]{*this={};return Step::Retire;};
        if(!motion.shown.w || motion.width!=w || motion.height!=h || !motion.lastBlock ||
           motion.lastBlock->dim!=sight.dim || now<motion.seen)return stop();
        // A late, single-frame miss while crossing the new seam should not
        // close and re-open the panel. The outer deadline still starts at
        // the last actual inventory, never at the last ray hit.
        if(now-motion.seen>=std::chrono::milliseconds(std::clamp(budgetMs,200,650)))return stop();
        if(!direct && (sight.direct || !first || !second ||
           (!seamHit(sight,*first,*second) && now-lastHit>=std::chrono::milliseconds(75))))return stop();
        auto hit=direct?*direct:*first;
        if(hit.dim!=sight.dim || entityTarget(hit))return stop();
        auto [chest,mate]=lookup(hit);
        if(!chest)return first?stop():Step::Normal;
        if(!mate || !pairDirection(hit,*mate))return stop();
        // Either half may come first. One common half alone means the pair
        // was rebuilt while waiting, not a seamless switch between boxes.
        if(first && ((first==hit || second==hit)!=(first==mate || second==mate)))return stop();
        if(direct || seamHit(sight,hit,*mate))lastHit=now;
        if(first!=hit && second!=hit)waitingSince=now;
        first=hit;second=mate;
        return Step::Waiting;
    }
};
} // namespace peek
