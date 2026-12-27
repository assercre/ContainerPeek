#pragma once
#include "FlightRig.h"
#include <mc/client/renderer/game/ItemInHandRenderer.h>
#include <mc/client/input/ClientMoveInputHandler.h>
#include <mc/entity/components/RawMoveInputComponent.h>
#include <mc/entity/components/MoveInputComponent.h>
#include <mc/entity/components/ActorHeadRotationComponent.h>
#include <ll/api/memory/Hook.h>
#include <ll/api/service/TargetedBedrock.h>

namespace peek::camera {
// Vanilla continues to turn the actual camera. It must not also turn the
// avatar's head, or the body turns toward the camera on the next frame.
LL_TYPE_INSTANCE_HOOK(
    LookOnly,ll::memory::HookPriority::Normal,LocalPlayer,
    &LocalPlayer::_applyTurnDelta,void,Vec2 const& delta
){
    if(!flight.enabled()){origin(delta);return;}
    auto c=ll::service::getClientInstance();
    if(!c || !flight.active(&*c) || c->getLocalPlayer()!=this){origin(delta);return;}
    auto head=getEntityContext().tryGetComponent<ActorHeadRotationComponent>();
    if(!head){origin(delta);return;}
    float yaw=head->mYHeadRot;
    origin(delta);
    if(auto live=getEntityContext().tryGetComponent<ActorHeadRotationComponent>())
        live->mYHeadRot=yaw;
}
LL_TYPE_INSTANCE_HOOK(
    SpectatorHand,ll::memory::HookPriority::Normal,ItemInHandRenderer,
    &ItemInHandRenderer::renderFirstPerson,void,BaseActorRenderContext& context,
    Matrix const& projection,ItemContextFlags flags
){
    if(!flight.active(&mClient))origin(context,projection,flags);
}
} // namespace peek::camera
