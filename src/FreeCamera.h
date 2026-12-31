#pragma once
#include "CameraPick.h"
#include "WorkBudget.h"
#include "SpectatorView.h"
#include <mc/world/level/Tick.h>
#include <ll/api/memory/Hook.h>
#include <mc/client/renderer/game/LevelRendererPlayer.h>
#include <mc/deps/renderer/Camera.h>
#include <mc/deps/ecs/gamerefs_entity/EntityContext.h>
#include <mc/deps/minecraft_camera/components/ActiveCameraComponent.h>
#include <mc/deps/minecraft_camera/components/CameraDirectLookComponent.h>
#include <mc/deps/minecraft_camera/components/CameraRenderPlayerModelComponent.h>
#include <mc/deps/minecraft_camera/components/CameraOffsetComponent.h>
#include <mc/deps/vanilla_camera/components/UpdatePlayerFromCameraComponent.h>
#include <mutex>

namespace peek::camera {
struct Rendered {
    IClientInstance const* owner{};
    Point eye{},forward{};
    Clock::time_point when{};
    std::optional<Sight> selected;
    bool internal=false;
    int dimension{};
    Point right{},up{};
    float zoom{},alpha=1.f;
};
extern std::atomic_bool tracking;
inline std::mutex frameMutex;
inline Rendered frame;
inline std::atomic_bool listen=false;
inline std::atomic_bool needView=false;
inline std::atomic_bool focusTracking=false;
// Creaking links also need the live view when no villager is selected.
inline std::atomic_bool heartTracking=false;
inline std::atomic_bool barTracking=false;
inline std::atomic_uint64_t life=1;
inline std::atomic<int> previewDistance=int(cameraReach);
inline Sight worldPick(LocalPlayer& p,Pose const& pose,Clock::time_point when,uint64_t ignoredRuntimeId=0){
    thread_local work::Ray sample;
    thread_local uint64_t lastIgnored=0;
    if(lastIgnored!=ignoredRuntimeId){
        sample.pose.reset();
        lastIgnored=ignoredRuntimeId;
    }
    auto range=previewDistance.load(std::memory_order_relaxed);
    return sample.trace(life.load(std::memory_order_relaxed),p.getLevel().getCurrentTick().tickID,
        when,pose,[&]{return pick(p,pose,range,ignoredRuntimeId);},range);
}
inline std::atomic<IClientInstance const*> guideOwner=nullptr;
inline void forget(){
    ++life;
    needView=false;
    heartTracking=false;
    barTracking=false;
    guideOwner=nullptr;
    std::lock_guard lock(frameMutex);
    frame={};
}
// The rendered world position lives on the renderer. mce::Camera is
// camera-relative and its position can be zero even far from the origin.
LL_TYPE_INSTANCE_HOOK(
    Capture, ll::memory::HookPriority::Highest, LevelRendererPlayer,
    &LevelRendererPlayer::setupCamera, void, mce::Camera& camera, float alpha
) {
    origin(camera,alpha);
    bool requested=flight.active(&mClientInstance);
    bool markers=focusTracking.load(std::memory_order_relaxed) || tracking.load(std::memory_order_relaxed) || heartTracking.load(std::memory_order_relaxed)
                 || barTracking.load(std::memory_order_relaxed);
    bool needed=markers || needView.load(std::memory_order_relaxed);
    if((!requested && !needed) || camera.viewMatrixStack->stack->empty())return;
    auto const& m=*camera.viewMatrixStack->top()._m;
    Point forward{-m[0][2],-m[1][2],-m[2][2]};
    auto norm=length(forward);
    if(!std::isfinite(norm) || norm<1.e-6)return;
    for(auto& d:forward)d/=norm;
    if(requested && !flight.observe(&mClientInstance,forward))return;
    if(!needed)return;
    Rendered f{&mClientInstance,point(mCameraPos.get()),forward,Clock::now()};
    if(markers){
        f.right={m[0][0],m[1][0],m[2][0]};
        f.up={m[0][1],m[1][1],m[2][1]};
        f.alpha=alpha;
        if(!camera.projectionMatrixStack->stack->empty()){
            auto const& p=*camera.projectionMatrixStack->top()._m;
            if(std::abs(p[2][3])>.5f)f.zoom=std::abs(p[1][1]);
        }
        if(!(f.zoom>.1f && f.zoom<20.f)){
            float angle=getFov(alpha,true);
            if(angle>6.f && angle<170.f)f.zoom=1.f/std::tan(angle*.00872664626f);
        }
    }
    f.internal=requested;
    if(requested){
        auto state=flightPose(&mClientInstance);
        if(!state)return;
        f.dimension=state->dim;
    }
    std::lock_guard lock(frameMutex);
    frame=f;
}
struct View {
    bool detached{};
    std::optional<Pose> pose;
    Clock::time_point when{};
    std::optional<Sight> selected;
};
inline MinecraftCamera::CameraOffsetComponent const* lamiumOffset(LocalPlayer& player) {
    if(!listen.load(std::memory_order_relaxed) || flight.enabled())return nullptr;
    auto& registry=player.getEntityContext().getRegistry();
    for(auto id:registry.view<MinecraftCamera::ActiveCameraComponent>()){
        // Lamium FreeCamera switches to a detached first-person rig with
        // the body visible. Ordinary third person and Freelook do not qualify.
        if(!registry.valid(id) ||
           !registry.all_of<MinecraftCamera::CameraDirectLookComponent,
                            MinecraftCamera::CameraRenderPlayerModelComponent>(id) ||
           registry.all_of<VanillaCamera::UpdatePlayerFromCameraComponent>(id))continue;
        auto* offset=registry.try_get<MinecraftCamera::CameraOffsetComponent>(id);
        if(offset)return offset;
    }
    return nullptr;
}
inline bool lamiumActive(LocalPlayer& player){return lamiumOffset(player)!=nullptr;}
inline View current(IClientInstance const& client,LocalPlayer& player) {
    auto requested=flightPose(&client);
    auto offset=requested?nullptr:lamiumOffset(player);
    if(!offset && !requested)return {};
    int dim=int(player.getDimensionId());
    Rendered shot;
    {std::lock_guard lock(frameMutex);shot=frame;}
    // Aim at the exact frame shown. The input thread may already have
    // advanced the flight path for the next frame.
    if(shot.owner!=&client || Clock::now()-shot.when>std::chrono::milliseconds(250) ||
       shot.internal!=requested.has_value() || (requested && (shot.dimension!=dim || requested->dim!=dim)))
        return {true,{}};
    if(shot.selected && shot.selected->dim==dim){
        auto const& s=*shot.selected;
        return {true,Pose{s.dim,s.eye,s.direction},shot.when,shot.selected};
    }
    Point eye=shot.eye;
    if(offset){
        auto const& delta=*offset->mEntityOffset;
        Point estimate=bodyEye(player);
        estimate[0]+=delta.x; estimate[1]+=delta.y; estimate[2]+=delta.z;
        if(distance(estimate,shot.eye)>=1.0)eye=estimate;
    }
    Pose pose{dim,eye,shot.forward};
    return {true,valid(pose)?std::optional{pose}:std::nullopt,shot.when};
}
} // namespace peek::camera
