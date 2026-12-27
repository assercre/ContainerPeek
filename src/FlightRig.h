#pragma once
#include "Flight.h"
#include <mc/client/game/IClientInstance.h>
#include <mc/client/options/IOptionRegistry.h>
#include <mc/client/player/LocalPlayer.h>
#include <mc/deps/ecs/gamerefs_entity/EntityContext.h>
#include <mc/deps/minecraft_camera/components/ActiveCameraComponent.h>
#include <mc/deps/minecraft_camera/components/AllowInsideBlockRenderComponent.h>
#include <mc/deps/minecraft_camera/components/CameraDirectLookComponent.h>
#include <mc/deps/minecraft_camera/components/CameraOffsetComponent.h>
#include <mc/deps/minecraft_camera/components/CameraRenderPlayerModelComponent.h>
#include <mc/deps/vanilla_camera/components/UpdatePlayerFromCameraComponent.h>
#include <mc/deps/shared_types/v1_21_100/camera/PlayerViewMode.h>

namespace peek::camera {
// A short-lived lease on one vanilla first-person camera. Only store values
// and versioned identities. Look up the components afresh on every frame.
class FlightRig {
    using Focus=MinecraftCamera::ActiveCameraComponent;
    using Look=MinecraftCamera::CameraDirectLookComponent;
    using Offset=MinecraftCamera::CameraOffsetComponent;
    using Body=MinecraftCamera::CameraRenderPlayerModelComponent;
    using Inside=MinecraftCamera::AllowInsideBlockRenderComponent;
    using Link=VanillaCamera::UpdatePlayerFromCameraComponent;
    static constexpr int first=int(SharedTypes::v1_21_100::PlayerViewMode::FirstPerson);
    IClientInstance const* clientId{};
    void const* registryId{};
    uint64_t actor{};
    int dim{},prior=-1;
    Clock::time_point deadline{};
    EntityId cameraId{};
    bool owned{},addedOffset{},addedBody{},addedInside{},unlinked{};
    Link::LookMode mode{};
    float yaw{},pitch{};
    Point base{};
    bool same(IClientInstance const& client,LocalPlayer& p)const{
        return clientId==&client && registryId==&p.getEntityContext().getRegistry() &&
            p.hasRuntimeID() && p.getRuntimeID().rawID==actor;
    }
public:
    enum class Status { Wait,Ready,Failed };
    bool pending()const{return clientId && !owned;}
    bool engaged()const{return clientId!=nullptr;}
    bool start(IClientInstance& client,LocalPlayer& p,Clock::time_point now){
        if(engaged() || !p.hasRuntimeID())return false;
        clientId=&client;actor=p.getRuntimeID().rawID;dim=int(p.getDimensionId());
        registryId=&p.getEntityContext().getRegistry();
        deadline=now+std::chrono::milliseconds(1200);
        auto& options=client.getOptions();
        int perspective=options.getPlayerViewPerspective();
        if(perspective!=first){
            prior=perspective;
            options.setPlayerViewPerspective(first);
        }
        return true;
    }
    Status acquire(IClientInstance& client,LocalPlayer& p,Clock::time_point now){
        if(!pending() || !same(client,p) || dim!=int(p.getDimensionId()) || now>deadline)return Status::Failed;
        auto& ecs=p.getEntityContext().getRegistry();
        for(auto id:ecs.view<Focus>()){
            if(!ecs.valid(id))continue;
            auto* look=ecs.try_get<Look>(id);
            if(!look)continue; // Wait until an orbit camera has really switched.
            auto* link=ecs.try_get<Link>(id);
            if(!link)return Status::Failed; // Detached by another provider.
            yaw=look->mYaw;pitch=look->mPitch;mode=link->mLookMode;
            if(!std::isfinite(yaw) || !std::isfinite(pitch))return Status::Failed;
            cameraId=id;owned=true;
            auto* existing=ecs.try_get<Offset>(id);
            if(existing){
                auto const& v=existing->mEntityOffset.get();
                base={v.x,v.y,v.z};
                if(!std::isfinite(length(base)))return Status::Failed;
            }else{
                ecs.emplace<Offset>(id);
                addedOffset=true;
                auto* offset=ecs.try_get<Offset>(id);
                if(!offset)return Status::Failed;
                offset->mEntityOffset.get()=glm::vec3(0.f);
            }
            if(!ecs.all_of<Body>(id)){ecs.emplace<Body>(id);addedBody=true;}
            if(!ecs.all_of<Inside>(id)){ecs.emplace<Inside>(id);addedInside=true;}
            ecs.remove<Link>(id);
            unlinked=true;
            return Status::Ready;
        }
        return Status::Wait;
    }
    bool move(IClientInstance& client,LocalPlayer& p,Point delta)const{
        if(!owned || !same(client,p) || int(p.getDimensionId())!=dim || !std::isfinite(length(delta)))return false;
        auto& ecs=p.getEntityContext().getRegistry();
        if(!ecs.valid(cameraId) || !ecs.all_of<Focus,Look,Offset>(cameraId))return false;
        // Some input transitions reinstate the turn link on the same rig.
        if(ecs.all_of<Link>(cameraId))ecs.remove<Link>(cameraId);
        auto& v=ecs.get<Offset>(cameraId).mEntityOffset.get();
        v.x=float(base[0]+delta[0]);v.y=float(base[1]+delta[1]);v.z=float(base[2]+delta[2]);
        return true;
    }
    void release(IClientInstance* client,bool worldGone=false)noexcept{
        if(!engaged())return;
        if(client==clientId){
            try{
                auto* p=worldGone?nullptr:client->getLocalPlayer();
                if(owned && p && same(*client,*p)){
                    auto& ecs=p->getEntityContext().getRegistry();
                    if(ecs.valid(cameraId)){
                        if(addedInside)ecs.remove<Inside>(cameraId);
                        if(addedBody)ecs.remove<Body>(cameraId);
                        if(addedOffset)ecs.remove<Offset>(cameraId);
                        else if(auto* o=ecs.try_get<Offset>(cameraId)){
                            auto& v=o->mEntityOffset.get();
                            v.x=float(base[0]);v.y=float(base[1]);v.z=float(base[2]);
                        }
                        if(unlinked){
                            if(auto* l=ecs.try_get<Look>(cameraId)){
                                l->mYaw=yaw;l->mPitch=pitch;l->mYawDelta=0.f;
                            }
                            if(!ecs.all_of<Link>(cameraId))ecs.emplace<Link>(cameraId).mLookMode=mode;
                        }
                    }
                }
            }catch(...){}
            try{
                if(prior>=0 && client->getOptions().getPlayerViewPerspective()==first)
                    client->getOptions().setPlayerViewPerspective(prior);
            }catch(...){}
        }
        *this=FlightRig{};
    }
};
} // namespace peek::camera
