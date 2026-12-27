#pragma once
#include "Sight.h"
#include <type_traits>

namespace peek::camera {
struct Pose {
    int dim{};
    Point eye{},forward{};
};
inline double length(Point a) {return std::hypot(a[0],a[1],a[2]);}
inline double distance(Point a,Point b) {
    return length({a[0]-b[0],a[1]-b[1],a[2]-b[2]});
}
inline Point at(Sight const& s,double t) {
    return {s.eye[0]+s.direction[0]*t,s.eye[1]+s.direction[1]*t,s.eye[2]+s.direction[2]*t};
}
inline bool valid(Pose const& p) {
    double n=length(p.forward);
    return std::isfinite(n) && std::abs(1.-n)<.001 &&
        std::abs(p.eye[0])<=30000000. && std::abs(p.eye[2])<=30000000. && std::abs(p.eye[1])<=4096.;
}
inline bool inWorld(Pose const& p,int dim) {
    return p.dim==dim && valid(p);
}
// No block, entity, player or inventory IDs are accepted from the camera.
inline std::string serialize(Pose const& p) {
    if(!valid(p)) return {};
    std::string data;
    auto append=[&](uint32_t u){
        for(int i=0;i<4;i++)data.push_back(char((u>>(8*i))&255));
    };
    append(std::bit_cast<uint32_t>(int32_t(p.dim)));
    for(auto v:{p.eye,p.forward}) for(auto a:v)append(std::bit_cast<uint32_t>(float(a)));
    return toText(data);
}
// Only negotiated peers use the extra two hex digits. The server still
// traces its own ray and applies its configured distance ceiling.
inline std::string serializeRange(Pose const& p,int reach){
    if(reach<1 || reach>maxViewDistance)return {};
    auto out=serialize(p);if(out.empty())return {};
    constexpr char hex[]="0123456789abcdef";
    out+=hex[reach>>4];out+=hex[reach&15];
    return out;
}
inline std::optional<Pose> parse(std::string_view wire) {
    if(wire.size()!=56)return {};
    uint32_t words[7]{};
    for(unsigned i=0;i<56;++i){
        char c=wire[i];
        unsigned d=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:16;
        if(d>15)return {};
        words[i/8]|=d << (4*((i%8)^1));
    }
    Pose p{std::bit_cast<int32_t>(words[0])};
    for(int i=0;i<3;i++){
        p.eye[i]=std::bit_cast<float>(words[1+i]);
        p.forward[i]=std::bit_cast<float>(words[4+i]);
    }
    return valid(p)?std::optional{p}:std::nullopt;
}
struct Lease {
    std::optional<Pose> pose;
    Clock::time_point changed{};
    int reach=15;
    bool update(std::string_view wire,Clock::time_point now,bool negotiated=false) {
        if(wire=="off"){pose.reset();return true;}
        if(pose && now-changed<std::chrono::milliseconds(30))return false;
        int requested=15;
        if(negotiated && wire.size()==58){
            constexpr std::string_view hex="0123456789abcdef";
            auto hi=hex.find(wire[56]),lo=hex.find(wire[57]);
            if(hi==hex.npos || lo==hex.npos)return false;
            requested=int(hi*16+lo);
            if(requested<1 || requested>maxViewDistance)return false;
            wire.remove_suffix(2);
        }
        auto v=parse(wire);
        if(!v)return false;
        pose=v;reach=requested;changed=now;return true;
    }
    bool active(Clock::time_point now) const {
        return pose && now>=changed && now-changed<std::chrono::milliseconds(450);
    }
};
// Visit the voxels in order, testing actual selection shapes only in crossed cells.
template<class Visit> inline void walk(Sight const& ray,Visit&& visit) {
    if(ray.limit<=0)return;
    Point next{},delta{};
    int cell[3],step[3];
    for(unsigned i=0;i<3;i++){
        cell[i]=int(std::floor(ray.eye[i]));
        double d=ray.direction[i];
        step[i]=d<0?-1:1;
        delta[i]=std::abs(d)<1.e-10?100.:std::abs(1./d);
        next[i]=std::abs(d)<1.e-10?100.:(cell[i]+(d>0)-ray.eye[i])/d;
    }
    double entered=0.;
    for(int count=0;count<sightCellBudget;count++){
        Target here{ray.dim,cell[0],cell[1],cell[2]};
        if constexpr(std::is_invocable_v<Visit&,Target,double>){
            if(!visit(here,entered))return;
        }else if(!visit(here))return;
        double t=std::min({next[0],next[1],next[2]});
        if(t>ray.limit)return;
        entered=t;
        for(int i=0;i<3;i++)if(next[i]<=t+1.e-9){
            cell[i]+=step[i]; next[i]+=delta[i];
        }
    }
}
} // namespace peek::camera
