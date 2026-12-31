#pragma once
#include "Sight.h"
#include <sstream>
#include <tuple>

namespace peek::hsa {
using namespace std::chrono_literals;
enum class Kind : int { Other, Hut, Outpost, Monument, Fortress };
constexpr char const* titles[]={"未识别结构","女巫小屋","掠夺者前哨站","海底神殿","下界要塞"};
constexpr char const* species[]={"","女巫","掠夺者","守卫者","烈焰人、凋灵骷髅等"};
constexpr unsigned color(Kind k){return FocusOptions::hsaColors[int(k)];}
inline bool visible(Kind k,FocusOptions const& f){
    switch(k){
    case Kind::Hut:return f.hsaHut;
    case Kind::Outpost:return f.hsaOutpost;
    case Kind::Monument:return f.hsaMonument;
    case Kind::Fortress:return f.hsaFortress;
    default:return f.hsaOther;
    }
}
inline Kind structure(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(id.empty() || id.size()>48)return Kind::Other;
    char buf[48];size_t n=0;
    for(char c:id){
        if(c=='_' || c==' ' || c=='-')continue;
        buf[n++]=c>='A' && c<='Z'?char(c+32):c;
    }
    std::string_view key(buf,n);
    if(key=="witchhut" || key=="swamphut")return Kind::Hut;
    if(key=="pillageroutpost" || key=="outpost")return Kind::Outpost;
    if(key=="oceanmonument" || key=="monument")return Kind::Monument;
    if(key=="netherfortress" || key=="fortress")return Kind::Fortress;
    return Kind::Other;
}
struct Pos {
    int x{},y{},z{};
    bool operator==(Pos const&)const=default;
    bool valid()const{return std::abs(double(x))<=30000000 && std::abs(double(z))<=30000000 && std::abs(double(y))<=4096;}
};
struct Box {
    Pos lo,hi; // Inclusive block coordinates, converted to outer faces only at draw time.
    Kind kind{};
    bool contains(Pos p)const{
        return lo.x<=p.x && p.x<=hi.x && lo.z<=p.z && p.z<=hi.z && lo.y<=p.y && p.y<=hi.y;
    }
    bool valid()const{return lo.valid() && hi.valid() && contains(lo) && hi.y-lo.y<=511;}
    bool operator==(Box const&)const=default;
};
struct Spot {
    Pos at;
    Kind kind{};
    int count=1;
    bool operator==(Spot const&)const=default;
};
inline std::string coordinates(Pos p){
    return std::to_string(p.x)+"  "+std::to_string(p.y)+"  "+std::to_string(p.z);
}
inline std::optional<Box> boundary(Spot p,std::vector<Box> const& boxes){
    std::optional<Box> result;
    auto size=[](Box const& b){
        return (b.hi.x-b.lo.x+1)*(b.hi.y-b.lo.y+1)*(b.hi.z-b.lo.z+1);
    };
    for(auto const& b:boxes)if(b.contains(p.at) && (b.kind==p.kind || b.kind==Kind::Other)){
        if(!result || (b.kind==p.kind && result->kind!=p.kind) ||
           (b.kind==result->kind && size(b)<size(*result)))result=b;
    }
    return result;
}
constexpr int chunk(int n){return n/16-(n%16<0);}
struct Center {
    int dim{},x{},z{};
    bool operator==(Center const&)const=default;
    bool valid()const{return std::abs(double(x))<=1875000 && std::abs(double(z))<=1875000;}
    bool covers(Pos p,int radius)const{
        return p.valid() && std::abs(chunk(p.x)-x)<=radius && std::abs(chunk(p.z)-z)<=radius;
    }
};
inline std::optional<Center> center(int dim,double x,double z){
    if(!(std::abs(x)<=30000000 && std::abs(z)<=30000000))return {};
    return Center{dim,int(std::floor(x/16)),int(std::floor(z/16))};
}
// No client supplied position, dimension or free-camera offset. Only the
// owning level can select the center of a sample.
struct Request {
    int serial{},radius{};
    bool boxes{},extended{};
    bool operator==(Request const&)const=default;
    std::string wire()const{
        return "H "+std::to_string(serial)+" "+std::to_string(radius)+(extended?" 1 +":boxes?" 1":" 0");
    }
    static std::optional<Request> parse(std::string_view s){
        if(!s.starts_with("H ") || s.size()>20)return {};
        std::istringstream in{std::string(s.substr(2))};
        Request q;
        if(!(in>>q.serial>>q.radius>>q.boxes))return {};
        q.extended=s.ends_with(" +");
        if(q.serial<1 ||
           (q.radius!=1 && q.radius!=2) || s!=q.wire())return {};
        return q;
    }
};
struct Snapshot {
    // Max signed coordinates: 32 bytes/point and 54/box, plus the
    // header. A dense fortress may exceed 48 clipped pieces.
    static constexpr int pointLimit=96,legacyBoxes=48,boxLimit=92;
    static_assert(32*pointLimit+54*boxLimit+80<=8192);
    Center origin;
    bool partial=false;
    std::vector<Spot> points;
    std::vector<Box> boxes;
    bool operator==(Snapshot const&)const=default;
    void addBox(Box b){
        // Legacy and volume data can describe the exact same area. Keep
        // the identified record even when the anonymous one arrives first.
        for(auto& old:boxes)if(old.lo==b.lo && old.hi==b.hi){
            if(old.kind==Kind::Other)old.kind=b.kind;
            if(old.kind==b.kind || b.kind==Kind::Other)return;
        }
        if(boxes.size()>=boxLimit){partial=true;return;}
        boxes.push_back(b);
    }
    // A temporary view during a one-chunk move. Never extend its timestamp.
    Snapshot overlap(Center to,int radius)const{
        Snapshot kept{to,true};
        if(to.dim!=origin.dim || std::abs(to.x-origin.x)>1 || std::abs(to.z-origin.z)>1)return kept;
        for(auto const& s:points)if(to.covers(s.at,radius))kept.points.push_back(s);
        for(auto const& b:boxes)if(to.covers(b.lo,radius) && to.covers(b.hi,radius))kept.boxes.push_back(b);
        return kept;
    }
    // Preserve the world's exact positions. A bounding box can identify a
    // position but must never create one, even if its center looks suitable.
    void addPoint(Pos pos,Kind type){
        for(auto& s:points)if(s.at==pos){
            if(s.count<255)++s.count;else partial=true;
            if(type!=s.kind)s.kind=Kind::Other;
            return;
        }
        if(points.size()>=pointLimit){partial=true;return;}
        points.push_back({pos,type});
    }
    std::string pack(int serial,bool extended=true)const{
        if(!extended && boxes.size()>legacyBoxes){
            Snapshot legacy=*this;
            legacy.boxes.resize(legacyBoxes);
            legacy.partial=true;
            return legacy.pack(serial);
        }
        std::ostringstream out;
        out<<"H "<<serial<<' '<<origin.dim<<' '<<origin.x<<' '<<origin.z<<' '<<partial<<' '<<points.size()<<' '<<boxes.size();
        auto write=[&](Pos p){out<<' '<<p.x<<' '<<p.y<<' '<<p.z;};
        for(auto& p:points){write(p.at);out<<' '<<int(p.kind)<<' '<<p.count;}
        for(auto& b:boxes){write(b.lo);write(b.hi);out<<' '<<int(b.kind);}
        return out.str();
    }
    static std::optional<Snapshot> unpack(std::string_view wire,Request q,Center wanted){
        if(!wire.starts_with("H ") || wire.size()>8192 || !wanted.valid())return {};
        std::istringstream in{std::string(wire.substr(2))};
        Snapshot s;
        int serial,n,m;
        if(!(in>>serial>>s.origin.dim>>s.origin.x>>s.origin.z>>s.partial>>n>>m) || serial!=q.serial ||
           s.origin!=wanted || n<0 || n>pointLimit || m<0 || m>(q.boxes?boxLimit:0))return {};
        auto read=[&](Pos& p){return (in>>p.x>>p.y>>p.z) && wanted.covers(p,q.radius);};
        auto kind=[&](Kind& k){
            int i;
            if(!(in>>i) || i<0 || i>int(Kind::Fortress))return false;
            k=Kind(i);return true;
        };
        for(int i=0;i<n;++i){
            Spot p{};
            if(!read(p.at) || !kind(p.kind) || !(in>>p.count) || p.count<1 || p.count>255)return {};
            for(auto const& other:s.points)if(other.at==p.at)return {};
            s.points.push_back(p);
        }
        for(int i=0;i<m;++i){
            Box b{};
            if(!read(b.lo) || !read(b.hi) || !kind(b.kind) || !b.valid() ||
               chunk(b.lo.x)!=chunk(b.hi.x) || chunk(b.lo.z)!=chunk(b.hi.z) ||
               std::find(s.boxes.begin(),s.boxes.end(),b)!=s.boxes.end())return {};
            s.addBox(b);
        }
        if(!in.eof())return {};
        return s;
    }
};
// One chunk owns each entry. A conflicting overlap stays unclassified.
inline void recordChunk(Snapshot& out,Center at,bool showBoxes,std::vector<Pos> const& raw,
                        std::vector<Box> const& parts,std::vector<Box> const& owners={}){
    for(auto const& p:raw){
        if(!at.covers(p,0)){out.partial=true;continue;}
        Kind match{};
        for(auto const* group:{&parts,&owners}){
            bool found=false;
            for(auto& b:*group)if(b.kind!=Kind::Other && b.valid() && b.contains(p)){
                if(found && b.kind!=match){match=Kind::Other;break;}
                match=b.kind;found=true;
            }
            if(found)break;
        }
        out.addPoint(p,match);
    }
    if(!showBoxes)return;
    for(auto b:parts){
        if(!b.valid() || !at.valid())continue;
        // Export only the slice registered in the loaded chunk. A full
        // piece can straddle a seam even when no adjacent chunk is loaded.
        b.lo.x=std::max(b.lo.x,at.x*16);b.hi.x=std::min(b.hi.x,at.x*16+15);
        b.lo.z=std::max(b.lo.z,at.z*16);b.hi.z=std::min(b.hi.z,at.z*16+15);
        if(!b.contains(b.lo))continue;
        // Exclude unrelated village, cave and decoration boxes.
        if(b.kind==Kind::Other && std::none_of(raw.begin(),raw.end(),[&](Pos p){return b.contains(p);}))continue;
        out.addBox(b);
    }
}
// structureSpawnPos gives the search ceiling (e.g. hut/outpost: piece.maxY-3).
// Never extend through the roof or borrow an adjacent storey's floor.
// The piece minimum is the support layer. A candidate stands one layer above.
inline Box column(Spot p,std::vector<Box> const& parts){
    Box result{p.at,p.at,p.kind};
    if(p.kind==Kind::Other)return result;
    auto ceiling=[&](Box const& b){
        return b.hi.y-((p.kind==Kind::Hut || p.kind==Kind::Outpost)?3:0);
    };
    std::optional<int> base;
    for(auto const& b:parts){
        if(b.kind!=p.kind || !b.valid() || !b.contains(p.at) || ceiling(b)!=p.at.y)continue;
        if(base && *base!=b.lo.y)return result;
        base=b.lo.y;
    }
    if(base)result.lo.y=std::min(p.at.y,*base+1);
    return result;
}
// Pick a block pierced by the crosshair first, then the closest block.
// All three coordinates are used, including in multi-storey fortresses.
inline double columnRank(Box const& box,Sight const& sight){
    auto p=box.lo;
    double enter=0,leave=1024,dist=0;
    bool hit=sight.limit>0;
    int i=0;
    for(int v:{p.x,p.y,p.z}){
        double span=i==1?box.hi.y-box.lo.y+1.:1.;
        double a=double(v)-sight.eye[i],d=sight.direction[i++];
        double nearest=std::clamp(0.,a+.5,a+span-.5);
        dist+=nearest*nearest;
        if(std::abs(d)<1e-8){if(a>0 || a+span<0)hit=false;continue;}
        double u=a/d,vv=(a+span)/d;
        enter=std::max(enter,std::min(u,vv));leave=std::min(leave,std::max(u,vv));
    }
    return hit && enter<=leave?enter-1025:dist;
}
inline double rank(Pos p,Sight const& sight){return columnRank({p,p},sight);}
struct Lease {
    Request request{};
    Clock::time_point expiry{},next{};
    void update(std::string_view data,Clock::time_point now){
        if(data=="H 0"){request={};expiry={};return;}
        auto q=Request::parse(data);
        if(!q)return;
        request=*q;expiry=now+2700ms; // renewing never bypasses the sample limit
    }
    bool due(Clock::time_point now){
        if(!request.serial || now>=expiry || now<next)return false;
        next=now+1200ms;return true;
    }
};
}
