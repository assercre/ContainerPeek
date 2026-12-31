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
inline Sight trace(BlockSource& region,Actor const* viewer,Pose const& pose,double reach,uint64_t ignoredRuntimeId=0) {
    auto ray=sightLine(pose.dim,{},pose.eye,pose.forward,reach);
    if(!ray.limit || !valid(pose))return {pose.dim};
    ray.seamsChecked=true;
    // Include surfaces that lie exactly at the far plane. The distance
    // check below still uses the unextended reach.
    Vec3 from=vector3(ray.eye), to=vector3(at(ray,ray.limit+.0001));
    int lastX=INT32_MIN,lastZ=INT32_MIN;
    walk(ray,[&](Target cell,double entered){
        BlockPos pos{cell.x,cell.y,cell.z};
        // A chunk spans all heights. Only query availability when entering
        // a new column. Do not keep a chunk pointer across calls.
        int cx=cell.x>>4,cz=cell.z>>4;
        if(cx!=lastX || cz!=lastZ){
            if(!region.getChunkAt(pos)){
                ray.limit=std::max(0.,entered-.0001);
                return false;
            }
            lastX=cx;lastZ=cz;
        }
        auto const& block=region.getBlock(pos);
        if(block.isAir() || liquid(block.getTypeName()))return true;
        auto hit=block.clip(region,pos,from,to,ShapeType::Outline,{});
        if(hit.mType!=HitResultType::Tile){
            // Test the seam only when the ray actually passed through
            // a chest cell. No second DDA pass over empty space.
            if(block.getBlockType().mBlockEntityType!=BlockActorType::Chest)return true;
            auto mate=chestMate(region,cell);
            double distanceToGap=0.;
            if(!mate || !seamHit(ray,cell,*mate,&distanceToGap))return true;
            ray.direct=cell;
            ray.limit=distanceToGap;
            return false;
        }
        double d=distance(ray.eye,point(hit.mPos));
        if(!std::isfinite(d) || d>ray.limit+.00001)return true;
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
        // In a replay the first-person subject is distinct from the local observer.
        if(ignoredRuntimeId && uint64_t(a->getRuntimeID().rawID)==ignoredRuntimeId)continue;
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
inline Sight pick(Player& viewer,Pose const& pose,double reach,uint64_t ignoredRuntimeId=0) {
    if(pose.dim!=int(viewer.getDimensionId()))return {pose.dim};
    return trace(viewer.getDimensionBlockSource(),&viewer,pose,reach,ignoredRuntimeId);
}
} // namespace peek::camera
