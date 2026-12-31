#pragma once
#include "ChestHandoff.h"
#include "ChestDiagnostics.h"
#include <memory>

namespace peek {
// A seam is a positive geometric hit, not the short no-ray grace period.
inline std::optional<double> chestHit(Sight const& ray,Target a,Target b){
    if(ray.dim!=a.dim || !(ray.limit>0) || !pairDirection(a,b))return {};
    if(ray.direct)return (*ray.direct==a || *ray.direct==b)?std::optional{ray.limit}:std::nullopt;
    double entry{};
    if(!ray.seamsChecked && seamHit(ray,a,b,&entry) && entry>0)return entry;
    return {};
}
// A new server ray can reach the receiver several callbacks before the HUD
// moves. Keep only the decoder identity and the original pair coordinates.
// A hit on either original half or its verified seam can keep that sequence
// for <50 ms from receipt, never from repaint.
// On a new direct hit the caller still applies block, pair and lifetime checks.
struct ChestArrival {
    uint32_t revision{},sequence{};
    int64_t player{};
    Target target{},mate{};
    Clock::time_point receipt{};
    std::optional<std::pair<Target,Target>> origin{};
    static bool pair(Preview const& v){
        return v.mate && !v.pendingLoot && v.slots.size()==54 && pairDirection(v.target,*v.mate);
    }
    static bool direct(Preview const& v,Sight const& ray){
        return ray.dim==v.target.dim && ray.direct && ray.limit>0 && ray.limit<=bodyReach &&
               (ray.direct==v.target || ray.direct==v.mate);
    }
    void observe(Preview const& incoming,Preview const& visible,Sight const& oldRay,
                 uint32_t rev,uint32_t seq,int64_t viewer,Clock::time_point now){
        *this={};
        if(!rev || !seq || !pair(incoming) || !pair(visible) || !(oldRay.limit<=bodyReach) ||
           !chestHit(oldRay,visible.target,*visible.mate) ||
           incoming.target.dim!=visible.target.dim ||
           incoming.target==visible.target || incoming.target==visible.mate ||
           incoming.mate==visible.target || incoming.mate==visible.mate)return;
        *this={rev,seq,viewer,incoming.target,*incoming.mate,now,std::pair{visible.target,*visible.mate}};
    }
    bool take(Preview const& incoming,Sight const& ray,uint32_t rev,uint32_t seq,
              int64_t viewer,Clock::time_point now,bool sameAim=false){
        bool current=revision && revision==rev && sequence==seq && player==viewer &&
                     now>=receipt && now-receipt<std::chrono::milliseconds(50) &&
                     incoming.target==target && incoming.mate==mate && pair(incoming) &&
                     ray.dim==target.dim && ray.limit>0 && ray.limit<=bodyReach;
        bool eligible=current && direct(incoming,ray);
        // The old pair's two block positions are one aim. An empty ray by
        // itself never preserves it, even on consecutive no-direct callbacks.
        if(current && !eligible && origin)
            sameAim=chestHit(ray,origin->first,origin->second).has_value();
        if(!current || eligible || !sameAim)*this={};
        return eligible;
    }
};
// Three consecutive, already displayed double chests. Only the exact target's
// own last view can bridge a short wait. Nothing here advances the live clock,
// answers a server request, provides item details or changes the current aim.
struct ChestReturn {
    using Lifetime=std::weak_ptr<void const>;
    struct Entry {
        std::shared_ptr<Preview const> sample;
        Lifetime left,right;
        Clock::time_point receipt{};
        std::string id;
        Card card;
        Plan plan;
        float width{},height{};
        double reach{};
        std::optional<Clock::time_point> bridge;
        bool includes(Target t)const{return sample && (sample->target==t || sample->mate==t);}
    };
    // A -> B -> C -> A is common along a storage wall. Retain the third
    // receipt rather than extending any receipt's time or reach.
    std::array<Entry,3> entries{};
    bool active=false,remote=false;
    int64_t viewer{};
    int role{};
    chestdiag::Miss miss=chestdiag::Cold;
    Clock::time_point lastStored{};
    void clear(){
        if(active){for(auto& e:entries)e={};active=false;}
    }
    static bool recent(Clock::time_point now,Clock::time_point when){
        return now>=when && now-when<std::chrono::milliseconds(800);
    }
    // Only continue a validated, already visible handoff across the expiry
    // boundary. Never acquire a new return past 800 ms, extend the receipt,
    // or revive a different handoff. An extra 100 ms covers two server ticks.
    static bool continuing(Entry const& e, Clock::time_point now){
        return e.bridge && now>=*e.bridge && now-*e.bridge<std::chrono::milliseconds(220) &&
               now>=e.receipt && now-e.receipt<std::chrono::milliseconds(900);
    }
    void begin(bool enabled,bool network,int64_t player,int permission,Clock::time_point now,
               std::optional<Target> direct={}){
        miss=enabled?chestdiag::Cold:chestdiag::Disabled;
        if(!enabled || remote!=network || viewer!=player || role!=permission)clear();
        viewer=player;role=permission;remote=network;active=enabled;
        if(active)for(auto& e:entries)
            if(e.sample && ((!recent(now,e.receipt) && !continuing(e,now)) || e.left.expired() || e.right.expired())){
                if(direct && e.includes(*direct))miss=recent(now,e.receipt)?chestdiag::Changed:chestdiag::Expired;
                e={};
            }
    }
    template<class GetOwner>
    void remember(std::shared_ptr<Preview const> const& sample,Clock::time_point receipt,Clock::time_point now,
                  Sight const& ray,std::string_view id,Card const& card,Plan const& plan,float w,float h,GetOwner&& owner){
        if(!active || !sample || receipt<=lastStored || !recent(now,receipt) || !(ray.limit>0 && ray.limit<=bodyReach))return;
        auto const& v=*sample;
        // When the original live hit was in the seam, ray.limit is the
        // unobstructed ray length. Store only the actual entry distance.
        double reach=ray.limit;
        if(!ray.direct){
            if(!v.mate)return;
            auto entry=chestHit(ray,v.target,*v.mate);
            if(!entry || !(*entry<=ray.limit))return;
            reach=*entry;
        }else if(ray.dim!=v.target.dim || (*ray.direct!=v.target && ray.direct!=v.mate))return;
        lastStored=receipt;
        Entry* replace=nullptr;
        for(auto& e:entries){
            if(e.sample==sample){
                if(receipt>e.receipt){e.receipt=receipt;e.reach=reach;e.bridge.reset();}
                return;
            }
            if(e.includes(v.target) || (v.mate && e.includes(*v.mate)))e={};
            if(!replace || !e.sample || (replace->sample && e.receipt<replace->receipt))replace=&e;
        }
        if(!v.mate || v.pendingLoot || v.slots.size()!=54 || !pairDirection(v.target,*v.mate) ||
           card.tracking || card.details || card.health || card.villageRows || v.info || v.furnace || v.resident)return;
        auto a=owner(v.target),b=owner(*v.mate);
        if(a.expired() || b.expired())return;
        *replace={sample,std::move(a),std::move(b),receipt,std::string(id),card,plan,w,h,reach};
    }
    template<class Check>
    Entry const* find(Sight const& ray,ChestHandoff const& transfer,Clock::time_point now,
                      Clock::time_point lastLive,float w,float h,Check&& check){
        if(!active || !transfer.first || !transfer.second)return nullptr;
        auto hit=*transfer.first,mate=*transfer.second;
        auto reach=chestHit(ray,hit,mate);
        for(auto& e:entries){
            if(!e.includes(hit) && !e.includes(mate))continue;
            // Once a handoff fails, do not flash the cached inventory back on
            // a shorter ray. A fresh live receipt must establish a new entry.
            // A cached return already on screen may outlast the 150 ms
            // acquisition window by one slow tick. Never flash it back after
            // a miss or use the continuity window for a new return.
            int limit=e.bridge==lastLive?220:150;
            auto retire=[&](chestdiag::Miss reason){miss=reason;e={};return nullptr;};
            if(!reach || *reach>bodyReach || (remote && *reach>e.reach))return retire(chestdiag::Ray);
            if(now<lastLive || now-lastLive>=std::chrono::milliseconds(limit))return retire(chestdiag::Deadline);
            if(!recent(now,e.receipt) && !(e.bridge==lastLive && continuing(e,now)))return retire(chestdiag::Expired);
            if(!e.includes(hit) || !e.includes(mate) || e.width!=w || e.height!=h ||
               e.left.expired() || e.right.expired() || !check(e))return retire(chestdiag::Changed);
            e.bridge=lastLive;
            return &e;
        }
        return nullptr;
    }
};

// Only weak lifetime tokens survive the current call. The first binding of a
// new immutable receipt may ask the chunk for each token once. Repaints check
// the current owners without locking the chunk's storage.
struct ChestWitness {
    using Lifetime=ChestReturn::Lifetime;
    Target a{},b{};
    Lifetime left,right;
    bool haveLeft=false,haveRight=false,available=false;
    template<class Get>
    void fillMissing(Get&& get){
        if(!haveLeft){left=get(a);haveLeft=!left.expired();}
        if(!haveRight){right=get(b);haveRight=!right.expired();}
        available=haveLeft && haveRight;
    }
    template<class Get>
    void bind(Target first,Target second,Get&& get){
        a=first;b=second;
        haveLeft=haveRight=false;
        fillMissing(get);
    }
    bool same(Target first,Target second)const{
        return (first==a && second==b) || (first==b && second==a);
    }
    template<class Check>
    bool retained(Check&& check)const{
        // Even a partial capture (other chunk busy) can detect replacement.
        return (!haveLeft || (!left.expired() && check(a,left))) &&
               (!haveRight || (!right.expired() && check(b,right)));
    }
    Lifetime owner(Target t)const{return t==a?left:t==b?right:Lifetime{};}
};
struct LiveChest {
    std::weak_ptr<Preview const> source;
    ChestWitness pair;
    std::optional<Clock::time_point> attempted;
    template<class Get,class Check>
    bool accepts(std::shared_ptr<Preview const> const& sample,std::optional<Clock::time_point> receipt,
                 Get&& get,Check&& check){
        if(!sample->mate || sample->pendingLoot || sample->slots.size()!=54){*this={};return true;}
        if(source.lock()!=sample){
            source=sample;attempted=receipt;
            pair.bind(sample->target,*sample->mate,get);
        }else if(!pair.available && receipt && (!attempted || *receipt>*attempted)){
            // Unchanged packets reuse the preview pointer. Only a fresh receipt
            // may retry a busy chunk, and an existing owner must never be rebound.
            if(!pair.retained(check))return false;
            attempted=receipt;
            pair.fillMissing(get);
        }
        return pair.retained(check);
    }
};

// Single-use pin intent, not a pinned snapshot. A waiting callback must
// positively revalidate the pair to carry it into the next HUD pass.
struct ChestPin {
    struct Context {
        int64_t viewer{};
        unsigned world{},revision{};
        int role{},key{};
        bool remote{},camera{};
        std::optional<Target> special;
        bool operator==(Context const&)const=default;
    };
    Context context;
    ChestWitness pair;
    Clock::time_point pressed{},expires{};
    bool active()const{return pair.available;}
    bool cancelRepeated(bool pressedAgain){
        if(!pressedAgain || !active())return false;
        *this={};return true;
    }
    template<class Get>
    void arm(Context const& state,Sight const& ray,ChestHandoff const& transfer,
             Clock::time_point now,Clock::time_point deadline,Get&& get){
        *this={};
        if(!state.key || deadline<=now || !transfer.first || !transfer.second ||
           !chestHit(ray,*transfer.first,*transfer.second))return;
        pair.bind(*transfer.first,*transfer.second,get);
        context=state;pressed=now;
        expires=std::min(deadline,now+std::chrono::milliseconds(300));
    }
    template<class Check>
    bool valid(Context const& state,Sight const& ray,Clock::time_point now,Check&& check)const{
        return active() && context==state && now>=pressed && now<expires &&
               chestHit(ray,pair.a,pair.b) && pair.retained(check);
    }
    template<class Check>
    bool take(Context const& state,Sight const& ray,Clock::time_point now,
              Preview const& p,std::optional<Clock::time_point> receipt,Check&& check){
        // The receive callback can run after HUD start but before its snapshot.
        bool ok=receipt && *receipt>pressed && p.mate && p.slots.size()==54 &&
                !p.pendingLoot && pair.same(p.target,*p.mate) && valid(state,ray,std::max(now,*receipt),check);
        *this={};return ok;
    }
};
}
