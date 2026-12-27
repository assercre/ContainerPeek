#pragma once
#include "Preview.h"

namespace peek {
using Point=std::array<double,3>;
inline constexpr double bodyReach=6.;
inline constexpr double cameraReach=15.;
// A 3D segment crosses at most ceil(|dx|)+ceil(|dy|)+ceil(|dz|)
// boundaries. 2*length plus four covers start cells and rounding.
inline constexpr int sightCellBudget=2*maxViewDistance+4;
struct Sight {
    int dim{};
    std::optional<Target> direct;
    Point eye{}, direction{};
    double limit{};
    bool seamsChecked=false;
};
inline Sight sightLine(int dim, std::optional<Target> direct, Point eye, Point direction, double range) {
    double len=std::hypot(direction[0],direction[1],direction[2]);
    if (!std::isfinite(range) || range<=0 || !std::isfinite(len) || len<1.e-7)
        return {dim,direct};
    for (int i=0;i<3;++i) {
        if (!std::isfinite(eye[i]) || std::abs(eye[i])>31000000) return {dim,direct};
        direction[i]/=len;
    }
    return {dim,direct,eye,direction,std::min(double(maxViewDistance),range)};
}
// Intersect only the small unselectable strip between the two chest shapes.
// Stop at the first real block/entity, even when a chest lies behind it.
inline bool seamHit(Sight const& ray, Target a, Target b,double* entry=nullptr) {
    if (ray.limit<=0 || a.dim!=ray.dim || !pairDirection(a,b)) return false;
    constexpr double inset=1./16., gap=inset+0.002;
    bool alongX=a.x!=b.x;
    double x=std::max(a.x,b.x), z=std::max(a.z,b.z);
    Point lo{alongX?x-gap:x+inset,double(a.y),alongX?z+inset:z-gap};
    Point hi{alongX?x+gap:x+1-inset,a.y+14./16.,alongX?z+1-inset:z+gap};
    double start=0, end=ray.limit;
    for (int i=0;i<3;++i) {
        double d=ray.direction[i], o=ray.eye[i];
        if (std::abs(d)<1.e-9) {
            if (o<lo[i] || o>hi[i]) return false;
        } else {
            double t0=(lo[i]-o)/d, t1=(hi[i]-o)/d;
            if (t0>t1) std::swap(t0,t1);
            start=std::max(start,t0);
            end=std::min(end,t1);
            if (start>end) return false;
        }
    }
    if(entry)*entry=start;
    return true;
}
// Walk only the crossed cells, never assume that adjacent chests are paired.
template<class Lookup>
inline std::optional<Target> resolveSight(Sight const& ray, Lookup&& mateAt) {
    if (ray.seamsChecked || ray.limit<=0) return ray.direct;
    int cell[3], step[3];
    Point next{}, delta{};
    for (int i=0;i<3;++i) {
        double d=ray.direction[i];
        cell[i]=int(std::floor(ray.eye[i]));
        step[i]=d>0 ? 1 : -1;
        delta[i]=std::abs(d)>1.e-9 ? std::abs(1./d) : 100.;
        next[i]=std::abs(d)>1.e-9 ? (cell[i]+(d>0)-ray.eye[i])/d : 100.;
    }
    for (int visited=0;visited<sightCellBudget;++visited) {
        Target here{ray.dim,cell[0],cell[1],cell[2]};
        if (ray.direct==here) return here;
        for (unsigned dir=1;dir<=4;++dir) {
            auto there=neighbor(here,dir);
            if (there && seamHit(ray,here,*there) && mateAt(here)==there) return here;
        }
        int axis=next[1]<next[0] ? 1 : 0;
        if (next[2]<next[axis]) axis=2;
        if (next[axis]>ray.limit) break;
        cell[axis]+=step[axis];
        next[axis]+=delta[axis];
    }
    return ray.direct;
}
inline bool matches(Preview const& view,Sight const& sight) {
    if (sight.dim!=view.target.dim) return false;
    if (sight.direct==view.target) return true;
    return view.mate && (sight.direct==*view.mate || (!sight.seamsChecked && seamHit(sight,view.target,*view.mate)));
}
} // namespace peek
