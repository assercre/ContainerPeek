#pragma once
#include "Sight.h"
#include "PerfSections.h"
#include <ostream>

namespace peek::chestdiag {
// The report may be requested outside the render thread. It sees only counts
// and durations, never the transient pair used to validate a HUD submission.
enum Outcome : unsigned { Blank, Placeholder, Matched, Wrong, Partial, Cached, Count };
enum Miss : unsigned { Cold, Expired, Ray, Deadline, Changed, Disabled, MissCount };
struct Totals {
    std::array<std::atomic<uint64_t>,Count> outcomes{};
    std::array<std::atomic<uint64_t>,MissCount> waits{};
    std::atomic<uint64_t> starts{},halves{},withBlank{},withPlaceholder{},withWrong{},withCached{},withIndicator{};
    std::atomic<uint64_t> firstWaiting{},firstCached{},firstLive{},firstOther{},cachedThenWait{},waitThenCached{};
    perf209::Bucket first,visible,afterRetry,waiting;
    std::atomic<uint64_t> wait50{},wait120{},waitBlank{};
    std::atomic<uint64_t> early{},retry{},slow{},peakGap{},peakFrames{},peakRun{},peakRetry{};
};
inline Totals initial,switched;
inline void reset(){
    for(auto* s:{&initial,&switched}){
        for(auto& n:s->outcomes)n=0;
        for(auto& n:s->waits)n=0;
        s->starts=0;s->halves=0;s->withBlank=0;s->withPlaceholder=0;s->withWrong=0;
        s->withCached=0;s->withIndicator=0;
        s->firstWaiting=0;s->firstCached=0;s->firstLive=0;s->firstOther=0;
        s->cachedThenWait=0;s->waitThenCached=0;
        s->early=0;s->retry=0;s->slow=0;s->peakGap=0;s->peakFrames=0;s->peakRun=0;s->peakRetry=0;
        s->wait50=0;s->wait120=0;s->waitBlank=0;
        for(auto* b:{&s->first,&s->visible,&s->afterRetry,&s->waiting}){b->count=0;b->nanos=0;b->peak=0;}
    }
}
inline void write(std::ostream& out){
    if(!initial.starts.load() && !switched.starts.load())return;
    out<<"double chest HUD callbacks (not video frames), live pair only, first54=live, visible54=live or cached, waits from first aim callback\n";
    for(auto* s:{&initial,&switched}){
        uint64_t callbacks=0;
        for(auto& n:s->outcomes)callbacks+=n.load();
        auto n=s->first.count.load();
        auto visible=s->visible.count.load();
        auto done=s->waiting.count.load(),waits=s->withPlaceholder.load();
        out<<(s==&initial?"entry":"switch")<<" starts="<<s->starts.load()
           <<" callbacks="<<callbacks<<" half_changes="<<s->halves.load()
           <<" blank="<<s->outcomes[Blank].load()<<" placeholder="<<s->outcomes[Placeholder].load()
           <<" matched54="<<s->outcomes[Matched].load()<<" wrong_target="<<s->outcomes[Wrong].load()
           <<" partial="<<s->outcomes[Partial].load()<<" cached="<<s->outcomes[Cached].load()
           <<" runs_with_blank="<<s->withBlank.load()<<" runs_with_placeholder="<<s->withPlaceholder.load()
           <<" runs_with_indicator="<<s->withIndicator.load()<<" runs_with_wrong_target="<<s->withWrong.load()
           <<" first54="<<n<<" mean_ms="<<(n?double(s->first.nanos.load())/n/1e6:0.)
           <<" peak_ms="<<double(s->first.peak.load())/1e6
           <<" runs_with_cached="<<s->withCached.load()<<" visible54="<<visible
           <<" visible_mean_ms="<<(visible?double(s->visible.nanos.load())/visible/1e6:0.)
           <<" visible_peak_ms="<<double(s->visible.peak.load())/1e6
           <<" early="<<s->early.load()<<" retry="<<s->retry.load()<<" after_retry="<<s->afterRetry.count.load()
           <<" post_retry_peak_ms="<<s->afterRetry.peak.load()/1e6<<" over220="<<s->slow.load()
           <<" peak_run="<<s->peakRun.load()<<" peak_frames="<<s->peakFrames.load()
           <<" first_wait="<<s->firstWaiting.load()<<" first_cache="<<s->firstCached.load()
           <<" first_live="<<s->firstLive.load()<<" first_other="<<s->firstOther.load()
           <<" cached_then_wait="<<s->cachedThenWait.load()<<" wait_then_cached="<<s->waitThenCached.load()
           <<" wait_cold="<<s->waits[Cold].load()<<" wait_expired="<<s->waits[Expired].load()
           <<" wait_ray="<<s->waits[Ray].load()<<" wait_deadline="<<s->waits[Deadline].load()
           <<" wait_changed="<<s->waits[Changed].load()<<" wait_disabled="<<s->waits[Disabled].load()
           <<" wait_done="<<done<<" wait_unresolved="<<(waits>done?waits-done:0)
           <<" wait_mean_ms="<<(done?double(s->waiting.nanos.load())/done/1e6:0.)
           <<" wait_peak_ms="<<s->waiting.peak.load()/1e6
           <<" wait_ge50="<<s->wait50.load()<<" wait_ge120="<<s->wait120.load()<<" wait_blank="<<s->waitBlank.load()
           <<" peak_gap_ms="<<s->peakGap.load()/1e6<<" peak_retry="<<s->peakRetry.load()<<'\n';
    }
}
struct Tracker {
    Target hit{},mate{};
    Clock::time_point start{};
    Totals* group=nullptr;
    unsigned seen=0;
    Clock::time_point previous{},retryAt{};
    uint64_t frames{},maxGap{},run{};
    bool didRetry=false;
    Clock::time_point waitingAt{};
    bool waiting=false,blankDuringWait=false;
    void leave()noexcept{if(group)*this={};}
    bool matches(Target a,Target b)const{return (hit==a && mate==b) || (hit==b && mate==a);}
};

// Scope exits without a submitted card count as blanks, including early returns
// while waiting for a fresh packet. A half change doesn't restart the wait.
struct Callback {
    Tracker& track;
    Clock::time_point now;
    Outcome result=Blank;
    bool indicator=false,early=false,retried=false;
    Miss miss=Cold;
    template<class Mate>
    void observe(bool enabled,Sight const& ray,Mate&& mateAt)noexcept{
        if(enabled && ray.limit>0 && (!ray.direct || !entityTarget(*ray.direct)))try{
            // Trust the selected half. A seam can keep the current pair alive
            // without a second walk through all the blocks along the ray.
            auto hit=ray.direct;
            if(!hit && track.group && !ray.seamsChecked && seamHit(ray,track.hit,track.mate))hit=track.hit;
            if(hit && hit->dim==ray.dim){
                auto mate=mateAt(*hit);
                if(mate && pairDirection(*hit,*mate)){
                    if(!track.group || now<track.start || !track.matches(*hit,*mate)){
                        auto* group=track.group && track.hit.dim==hit->dim && now>=track.start?&switched:&initial;
                        track={*hit,*mate,now,group};
                        track.run=group->starts.fetch_add(1,std::memory_order_relaxed)+1;
                    }else if(track.hit!=*hit){
                        track.group->halves.fetch_add(1,std::memory_order_relaxed);
                        track.hit=*hit;track.mate=*mate;
                    }
                    return;
                }
            }
        }catch(...){/* A diagnostic lookup must not prevent a normal draw. */}
        track.leave();
    }
    void drawn(Preview const& p,bool cached)noexcept{
        if(!track.group)return;
        if(p.target!=track.hit && p.target!=track.mate)result=Wrong;
        else if(p.mate && !track.matches(p.target,*p.mate))result=Wrong;
        else if(!p.mate || p.slots.size()!=54 || p.pendingLoot)result=Partial;
        else result=cached?Cached:Matched;
    }
    ~Callback(){
        auto* s=track.group;
        if(!s)return;
        if(early)++s->early;
        if(retried){++s->retry;track.retryAt=now;track.didRetry=true;}
        if(!(track.seen&(1u<<Matched))){
            if(track.frames && now>track.previous)
                track.maxGap=std::max(track.maxGap,uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-track.previous).count()));
            track.previous=now;++track.frames;
        }
        s->outcomes[result].fetch_add(1,std::memory_order_relaxed);
        // Count the waiting surface exactly like the old empty grid, including
        // callbacks without dots. Record overlaps in order of first occurrence.
        if(!track.seen){
            if(result==Placeholder)++s->firstWaiting;
            else if(result==Cached)++s->firstCached;
            else if(result==Matched)++s->firstLive;
            else ++s->firstOther;
        }
        constexpr unsigned flag=1u<<Count;
        if(result==Placeholder && indicator && !(track.seen&flag)){
            track.seen|=flag;
            s->withIndicator.fetch_add(1,std::memory_order_relaxed);
        }
        // One sample per aim, from first placeholder to next live inventory.
        // Include intervening blanks. Unresolved waits never enter the mean.
        if(result==Placeholder && !(track.seen&(1u<<Placeholder))){
            track.waitingAt=now;track.waiting=true;
        }else if(track.waiting && result==Blank && !track.blankDuringWait){
            track.blankDuringWait=true;++s->waitBlank;
        }else if(track.waiting && result==Matched && now>=track.waitingAt){
            auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-track.waitingAt).count());
            s->waiting.record(ns);
            if(ns>=50000000)++s->wait50;
            if(ns>=120000000)++s->wait120;
            track.waiting=false;
        }
        if(track.seen&(1u<<result))return;
        if(result==Placeholder && (track.seen&(1u<<Cached)))++s->cachedThenWait;
        if(result==Cached && (track.seen&(1u<<Placeholder)))++s->waitThenCached;
        if(result==Cached)s->withCached.fetch_add(1,std::memory_order_relaxed);
        if((result==Cached || result==Matched) && !(track.seen&((1u<<Cached)|(1u<<Matched))))
            s->visible.record(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-track.start).count()));
        track.seen|=1u<<result;
        if(result==Blank)s->withBlank.fetch_add(1,std::memory_order_relaxed);
        if(result==Placeholder){
            s->withPlaceholder.fetch_add(1,std::memory_order_relaxed);
            s->waits[miss].fetch_add(1,std::memory_order_relaxed);
        }
        if(result==Wrong)s->withWrong.fetch_add(1,std::memory_order_relaxed);
        if(result==Matched){
            auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-track.start).count());
            if(ns>=220000000)++s->slow;
            if(track.didRetry && now>=track.retryAt)
                s->afterRetry.record(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-track.retryAt).count()));
            // Preserve wall time even across stalls. Correlate the peak with
            // HUD gaps without recording player identity or coordinates.
            if(ns>s->first.peak.load()){
                s->peakGap=track.maxGap;s->peakFrames=track.frames;s->peakRun=track.run;s->peakRetry=track.didRetry;
            }
            s->first.record(ns);
        }
    }
};
}
