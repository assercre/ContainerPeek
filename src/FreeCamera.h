#pragma once
#include "CameraPick.h"
#include "WorkBudget.h"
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
};
inline std::mutex frameMutex;
inline Rendered frame;
inline std::atomic_bool listen=false;
inline std::atomic_bool needView=false;
inline std::atomic_uint64_t life=1;
inline Sight worldPick(LocalPlayer& p,Pose const& pose,Clock::time_point when){
    thread_local work::Ray sample;
    return sample.trace(life.load(std::memory_order_relaxed),p.getLevel().getCurrentTick().tickID,
        when,pose,[&]{return pick(p,pose,cameraReach);});
}
inline std::atomic<IClientInstance const*> guideOwner=nullptr;
inline void forget(){
    ++life;
    needView=false;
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
    if(!needView.load(std::memory_order_relaxed) || camera.viewMatrixStack->stack->empty())return;
    auto const& m=*camera.viewMatrixStack->top()._m;
    Point forward{-m[0][2],-m[1][2],-m[2][2]};
    auto norm=length(forward);
    if(!std::isfinite(norm) || norm<1.e-6)return;
    for(auto& d:forward)d/=norm;
    Rendered f{&mClientInstance,point(mCameraPos.get()),forward,Clock::now()};
    std::lock_guard lock(frameMutex);
    frame=f;
}
struct View {
    bool detached{};
    std::optional<Pose> pose;
    Clock::time_point when{};
    std::optional<Sight> selected;
};
inline View current(IClientInstance const& client,LocalPlayer& player) {
    if(!listen.load(std::memory_order_relaxed))return {};
    auto& registry=player.getEntityContext().getRegistry();
    for(auto id:registry.view<MinecraftCamera::ActiveCameraComponent>()){
        // Lamium FreeCamera switches to a detached first-person rig with
        // the body visible. Ordinary third person and Freelook do not qualify.
        if(!registry.valid(id) ||
           !registry.all_of<MinecraftCamera::CameraDirectLookComponent,
                            MinecraftCamera::CameraRenderPlayerModelComponent>(id) ||
           registry.all_of<VanillaCamera::UpdatePlayerFromCameraComponent>(id))continue;
        auto* offset=registry.try_get<MinecraftCamera::CameraOffsetComponent>(id);
        if(!offset)continue;
        Rendered shot;
        {std::lock_guard lock(frameMutex);shot=frame;}
        if(shot.owner!=&client || Clock::now()-shot.when>std::chrono::milliseconds(250))
            return {true,{}};
        if(shot.selected && shot.selected->dim==int(player.getDimensionId())){
            auto const& s=*shot.selected;
            return {true,Pose{s.dim,s.eye,s.direction},shot.when,shot.selected};
        }
        auto const& delta=*offset->mEntityOffset;
        Point estimate=bodyEye(player);
        estimate[0]+=delta.x; estimate[1]+=delta.y; estimate[2]+=delta.z;
        Point eye=distance(estimate,shot.eye)<1.0?shot.eye:estimate;
        Pose pose{int(player.getDimensionId()),eye,shot.forward};
        return {true,valid(pose)?std::optional{pose}:std::nullopt,shot.when};
    }
    return {};
}
} // namespace peek::camera
