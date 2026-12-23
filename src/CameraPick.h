#pragma once
#include "ReadContainer.h"
#include "CameraRay.h"
#include <mc/world/phys/AABB.h>
#include <mc/world/phys/AABBHitResult.h>
#include <mc/world/level/ShapeType.h>

namespace peek::camera {
inline Point point(Vec3 const& v){return {v.x,v.y,v.z};}
inline Vec3 vector3(Point p){return {float(p[0]),float(p[1]),float(p[2])};}
inline bool liquid(std::string_view name) {
    if(name.starts_with("minecraft:"))name.remove_prefix(10);
    return name=="water" || name=="flowing_water" || name=="lava" || name=="flowing_lava";
}
inline Point bodyEye(Player const& player) {
    return point(player.getHeadPos());
}
// Only query loaded voxels. A partial block obstructs the ray where its
// outline is hit. Stop before considering entities behind that outline.
inline Sight trace(BlockSource& region,Actor const* viewer,Pose const& pose,double reach) {
    auto ray=sightLine(pose.dim,{},pose.eye,pose.forward,reach);
    if(!ray.limit || !valid(pose))return {pose.dim};
    Vec3 from=vector3(ray.eye), to=vector3(at(ray,ray.limit));
    walk(ray,[&](Target cell){
        BlockPos pos{cell.x,cell.y,cell.z};
        if(!region.getChunkAt(pos)){ray.limit=0;return false;}
        auto const& block=region.getBlock(pos);
        if(block.isAir() || liquid(block.getTypeName()))return true;
        auto hit=block.clip(region,pos,from,to,ShapeType::Outline,{});
        if(hit.mType!=HitResultType::Tile)return true;
        double d=distance(ray.eye,point(hit.mPos));
        if(!std::isfinite(d) || d>ray.limit+.001)return true;
        ray.direct=cell;
        ray.limit=std::min(ray.limit,d);
        return false;
    });
    if(!ray.limit)return ray;
    auto end=vector3(at(ray,ray.limit));
    Vec3 lo{std::min(from.x,end.x)-1,std::min(from.y,end.y)-1,std::min(from.z,end.z)-1};
    Vec3 hi{std::max(from.x,end.x)+1,std::max(from.y,end.y)+1,std::max(from.z,end.z)+1};
    for(Actor* a:region.fetchEntities(viewer,AABB{lo,hi},true,false)){
        if(!a || a->mRemoved || !a->hasRuntimeID())continue;
        auto hit=a->getAABB().clip(from,end);
        if(!hit.mIsHit)continue;
        double d=distance(ray.eye,point(hit.mPos));
        if(d<ray.limit){
            ray.limit=d;
            ray.direct=a->isPlayer()?std::nullopt:std::optional{forEntity(ray.dim,a->getRuntimeID().rawID)};
        }
    }
    return ray;
}
inline Sight pick(Player& viewer,Pose const& pose,double reach) {
    if(!inWorld(pose,int(viewer.getDimensionId())))return {pose.dim};
    return trace(viewer.getDimensionBlockSource(),&viewer,pose,reach);
}
} // namespace peek::camera
