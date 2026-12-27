#pragma once
#include "CameraRay.h"
#include <memory>
namespace peek::work {
// Compare the exact camera pose. Never bucket adjacent pixels together.
inline bool same(camera::Pose const& a,camera::Pose const& b) {
    return a.dim==b.dim && a.eye==b.eye && a.forward==b.forward;
}
struct Relay {
    std::optional<camera::Pose> last;
    Clock::time_point sent{};
    bool due(camera::Pose const& p,Clock::time_point now) const {
        if(!last)return true;
        auto age=now-sent;
        return age>=std::chrono::milliseconds(200) ||
               (age>=std::chrono::milliseconds(80) && !same(*last,p));
    }
    void mark(camera::Pose const& p,Clock::time_point now){last=p;sent=now;}
    bool stop(){bool active=last.has_value();last.reset();return active;}
};
struct Stamp {
    uint64_t tick{};
    Clock::time_point at{};
    bool current(uint64_t t,Clock::time_point now)const{
        return t==tick && now>=at && now-at<std::chrono::milliseconds(50);
    }
};
// Value copies only. No references to live block actors, items or entity data.
struct Display {
    std::optional<Target> key;
    Stamp stamp{};
    std::optional<Preview> base;
    bool bundle=false;
    std::optional<Preview> merged;
    std::weak_ptr<Preview const> source;
    void reset(){
        if(!key)return;
        key.reset();base.reset();bundle=false;merged.reset();source.reset();
    }
    template<class Read>
    void sample(std::optional<Target> t,uint64_t tick,Clock::time_point now,Read&& read){
        if(!t){reset();return;}
        if(key==t && stamp.current(tick,now))return;
        base=read(*t);key=t;stamp={tick,now};
        merged.reset();source.reset();
        bundle=base && std::any_of(base->slots.begin(),base->slots.end(),
              [](Slot const& s){return isBundle(s.id);});
    }
    Preview const* view(std::shared_ptr<Preview const> const& extra){
        if(!base)return extra.get();
        if(!bundle || !extra || extra->slots.size()!=base->slots.size())return &*base;
        if(merged && source.lock()==extra)return &*merged;
        merged=*base;source=extra;
        for(size_t i=0;i<merged->slots.size();++i){
            auto& slot=merged->slots[i];
            auto const& src=extra->slots[i];
            if(isBundle(slot.id) && src.id==slot.id && !src.contents.empty())slot.contents=src.contents;
        }
        return &*merged;
    }
};
struct Ray {
    uint64_t generation{};
    Stamp stamp{};
    std::optional<camera::Pose> pose;
    Sight ray;
    int reach{};
    bool steady{};
    template<class Cast>
    Sight trace(uint64_t life,uint64_t tick,Clock::time_point now,camera::Pose const& p,Cast&& cast,int range=0){
        // Only extend the interval after TWO equal samples. Moving the camera,
        // changing distance, rotating even slightly or aiming at an entity
        // bypasses the slower path. The UI and outline reuse exactly one ray.
        bool unchanged=pose && generation==life && reach==range && same(*pose,p);
        if(unchanged){
            if(stamp.current(tick,now))return ray;
            if(steady && tick>=stamp.tick && tick-stamp.tick<2 && now>=stamp.at &&
               now-stamp.at<std::chrono::milliseconds(100))return ray;
        }
        auto next=cast();
        steady=unchanged && now>stamp.at && now-stamp.at<std::chrono::milliseconds(125) &&
               tick>=stamp.tick && next.direct==ray.direct && next.limit==ray.limit &&
               (!next.direct || !entityTarget(*next.direct));
        ray=next;generation=life;stamp={tick,now};pose=p;reach=range;
        return ray;
    }
};
} // namespace peek::work
