#pragma once
#include "CameraPick.h"
#include "WorkBudget.h"
#include "Flight.h"
#include <ll/api/service/TargetedBedrock.h>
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
// Creaking links also need the live view when no villager is selected.
inline std::atomic_bool heartTracking=false;
inline std::atomic_bool barTracking=false;
inline std::atomic_uint64_t life=1;
inline std::atomic<int> previewDistance=int(cameraReach);
inline Sight worldPick(LocalPlayer& p,Pose const& pose,Clock::time_point when){
    thread_local work::Ray sample;
    auto range=previewDistance.load(std::memory_order_relaxed);
    return sample.trace(life.load(std::memory_order_relaxed),p.getLevel().getCurrentTick().tickID,
        when,pose,[&]{return pick(p,pose,range);},range);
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
struct View {
    bool detached{};
    std::optional<Pose> pose;
    Clock::time_point when{};
    std::optional<Sight> selected;
};
inline View current(IClientInstance const&,LocalPlayer&){return {};}
} // namespace peek::camera
