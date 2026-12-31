#pragma once
#include "Preview.h"
#include <chrono>
#include <cmath>
#include <functional>
#include <array>

namespace peek::camera {
// Skip only ordinary transparent panes/glass. Let the camera collision shape
// decide slab, stair, pane-frame and solid block hits. Tinted glass blocks sight.
inline bool blocksMarkerSight(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    return id!="glass" && id!="glass_pane" && id!="stained_glass" && id!="stained_glass_pane" &&
           !id.ends_with("_stained_glass") && !id.ends_with("_stained_glass_pane");
}
// No world pointers survive a frame. Set-associative lookup bounds the
// work for an HSA overlay even when all 48 boxes are in the frustum.
struct SightCache {
    using Time=std::chrono::steady_clock::time_point;
    struct Entry {Vec3 eye{},end{};Time at{};bool block=false,clear=false;unsigned token=0;};
    struct Lane {
        unsigned start=0,seen=0,next=0;
        void begin(){
            start=next<seen?next:0;
            seen=next=0;
        }
    } order[2];
    std::array<std::array<Entry,6>,256> samples{};
    unsigned generation=0,token=1;
    int dim=0;
    static bool close(Vec3 a,Vec3 b,float d){
        float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
        return x*x+y*y+z*z<=d*d;
    }
    static unsigned bucket(Vec3 v){
        auto cell=[](float x){return unsigned(int(std::floor(x*4.f)));};
        unsigned h=cell(v.x)*73856093u ^ cell(v.y)*19349663u ^ cell(v.z)*83492791u;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;
        return h&255;
    }
    void begin(unsigned gen,int dimension){
        if(gen!=generation || dimension!=dim){
            ++token;generation=gen;dim=dimension;
            order[0]=order[1]={};
        }
        for(auto& lane:order)lane.begin();
    }
};
// Each HUD pass has its own scope, including early returns and exceptions.
// A missing scope is the legacy renderer (all outlines, depth-tested bars).
struct OverlaySight {
    using Kind=OverlayKind;
    using Time=SightCache::Time;
    static inline thread_local OverlaySight* current=nullptr;
    OverlaySight* prior=current;
    SightCache& cache;
    OverlayRules rules;
    Time now;
    std::function<bool(Vec3,Vec3,bool)> test;
    bool locked=false;
    std::array<uint64_t,6> pinned{};
    // One special target at most. Record its actual resolved key (e.g. pillow)
    // to avoid stacking the generic focus frame and a link endpoint frame.
    std::optional<Target> framed;
    static bool claimed(Target t){return current && current->framed==t;}
    static bool health(uint64_t id){
        if(!current)return true;
        auto& ids=current->pinned;
        return current->rules.get(Kind::Health,int(std::find(ids.begin(),ids.end(),id)!=ids.end()));
    }
    int budget=24,bulk=14;
    OverlaySight(SightCache& c,OverlayRules const& r,Time t,unsigned gen,int dim,
                 std::function<bool(Vec3,Vec3,bool)> fn):cache(c),rules(r),now(t),test(std::move(fn)){
        cache.begin(gen,dim);
        current=this;
    }
    OverlaySight(OverlaySight const&)=delete;
    ~OverlaySight(){current=prior;}
    static bool enabled(Kind k){return !current || current->rules.get(k,int(current->locked));}
    static bool through(Kind k){return current?current->rules.get(k,2):k!=Kind::Health;}
    static float opacity(bool line){return current?current->rules.opacity(line):1.f;}
    static bool inRange(Vec3 p,bool line){
        int r=current?current->rules.range(line):0;
        return !r || p.x*p.x+p.y*p.y+p.z*p.z<=float(r*r);
    }
    static Vec3 middle(Vec3 a,Vec3 b){return {(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};}
    static Vec3 lerp(Vec3 a,Vec3 b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
    bool sample(Vec3 eye,Vec3 delta,bool block,bool dense){
        float d=delta.x*delta.x+delta.y*delta.y+delta.z*delta.z;
        if(!(d>=0 && d<1024.f*1024.f))return false;
        if(d<.0025f)return true;
        Vec3 end{eye.x+delta.x,eye.y+delta.y,eye.z+delta.z};
        if(!(std::abs(end.x)<=30001024.f && std::abs(end.y)<8192.f && std::abs(end.z)<=30001024.f))return false;
        auto ttl=std::chrono::milliseconds(dense?180:80);
        auto& lane=cache.order[int(dense)];
        auto index=lane.seen++;
        auto& set=cache.samples[SightCache::bucket(end)];
        auto* replace=&set[0];
        bool previous=false;
        for(auto& e:set){
            if(e.token!=cache.token){replace=&e;continue;}
            if(e.block==block && SightCache::close(e.end,end,.06f)){
                bool nearby=SightCache::close(e.eye,eye,.10f);
                if(nearby && now-e.at<ttl)return e.clear;
                previous=nearby && e.clear && now-e.at<ttl*2;
                replace=&e;break;
            }
            if(replace->token==cache.token && e.at<replace->at)replace=&e;
        }
        // Advance by requested sample, not just by successful hits. A moving
        // camera and many stale points must not monopolize the front of the list.
        if(!budget || (dense && !bulk) || index<lane.start)return previous;
        --budget;if(dense)--bulk;
        lane.next=index+1;
        bool clear=test(eye,end,block);
        *replace={eye,end,now,block,clear,cache.token};
        return clear;
    }
    static bool point(Kind k,Vec3 eye,Vec3 p,bool block=false,bool dense=false){
        return enabled(k) && inRange(p,false) && (through(k) || current->sample(eye,p,block,dense));
    }
    static bool body(Kind k,Vec3 eye,Vec3 lo,Vec3 hi){
        auto p=middle(lo,hi);
        if(!enabled(k) || !inRange(p,false))return false;
        if(through(k) || current->sample(eye,p,false,false))return true;
        // A slab may hide the torso while the head is still visible.
        if(hi.y-lo.y<.35f)return false;
        p.y=hi.y-std::min(.28f,(hi.y-lo.y)*.2f);
        return current->sample(eye,p,false,false);
    }
    static bool link(Kind k,Vec3 eye,Vec3 a,Vec3 b,bool blocks=false){
        if(!enabled(k) || !inRange(a,true) || !inRange(b,true))return false;
        if(through(k))return true;
        bool left=current->sample(eye,a,blocks,blocks);
        bool right=current->sample(eye,b,blocks,blocks);
        return left && right && (blocks || current->sample(eye,middle(a,b),false,false));
    }
    template<class Mesh>
    static void trace(Kind k,Mesh& mesh,Vec3 eye,Vec3 a,Vec3 b,float width,float reveal,int style){
        if(!enabled(k) || !inRange(a,true) || !inRange(b,true))return;
        if(through(k)){mesh.segment(a,b,width,true,reveal,style);return;}
        // Preserve the animated endpoint before dividing the line into visible runs.
        if(reveal<1.f){
            float z0=std::max(.055f,mesh.dot(a,mesh.forward)),z1=std::max(.055f,mesh.dot(b,mesh.forward));
            b=lerp(a,b,reveal*z0/((1.f-reveal)*z1+reveal*z0));
        }
        float d=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
        if(!std::isfinite(d))return;
        int n=int(std::clamp(std::ceil(d/2.f),2.f,8.f));
        int start=-1;
        for(int i=0;i<=n;++i){
            bool visible=current->sample(eye,lerp(a,b,float(i)/n),false,false);
            if(visible && start<0)start=i;
            if(start<0 || (visible && i<n))continue;
            int end=visible?i:i-1;
            if(end>start)mesh.segment(lerp(a,b,float(start)/n),lerp(a,b,float(end)/n),width,end==n,1.f,style);
            start=-1;
        }
    }
    // A camera can be inside a volume. Limit whole regions by nearest face,
    // then test edges individually for occlusion rather than probing the center.
    template<class Mesh>
    static void bounds(Kind k,Mesh& mesh,Vec3 eye,Vec3 lo,Vec3 hi,float width,float limit=32.f){
        if(!enabled(k))return;
        if(!(lo.x<hi.x && lo.y<hi.y && lo.z<hi.z) ||
            hi.x-lo.x>limit || hi.y-lo.y>limit || hi.z-lo.z>limit)return;
        if(!inRange({std::clamp(0.f,lo.x,hi.x),std::clamp(0.f,lo.y,hi.y),std::clamp(0.f,lo.z,hi.z)},false))return;
        if(through(k)){mesh.box(lo,hi,width,limit);return;}
        auto corner=[&](int i){return Vec3{i&1?hi.x:lo.x,i&2?hi.y:lo.y,i&4?hi.z:lo.z};};
        for(int i=0;i<8;++i)for(int j=1;j<=4;j*=2)if(!(i&j)){
            auto a=corner(i),b=corner(i|j);
            if(current->sample(eye,middle(a,b),false,true))mesh.segment(a,b,width);
        }
    }
};
} // namespace peek::camera
