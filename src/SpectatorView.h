#pragma once
#include "FlightRig.h"
#include <mc/client/renderer/game/ItemInHandRenderer.h>
#include <mc/client/entity/systems/ClientInputUpdateSystem.h>
#include <mc/client/input/ClientMoveInputHandler.h>
#include <mc/client/game/ClientInputCallbacks.h>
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
LL_STATIC_HOOK(
    HoldPerspective,ll::memory::HookPriority::Normal,
    &ClientInputCallbacks::handleTogglePerspectiveButtonPress,void,IClientInstance& client
){
    if(!flight.active(&client))origin(client);
}
// Read remapped keyboard/gamepad movement after vanilla's input extraction.
// Consume just the movement fields on the owner, preserving look and device state.
LL_STATIC_HOOK(
    FlightInput,ll::memory::HookPriority::Normal,&ClientInputUpdateSystem::extractRawHIDInput,void,
    MovementAbilitiesComponent const& abilities,MoveInputComponent const& input,
    ActorDataFlagComponent const& data,RawMoveInputComponent& raw,
    Optional<SneakingComponent const> sneak,Optional<WasInWaterFlagComponent const> water
){
    origin(abilities,input,data,raw,sneak,water);
    if(!flight.enabled())return;
    auto c=ll::service::getClientInstance();
    if(!c || !flight.active(&*c) || ClientMoveInputHandler::getMoveInput(*c)!=&input)return;
    using F=MoveInputState::Flag;
    auto& bits=raw.mRawInput->mFlagValues.get();
    auto down=[&](F f){return bits.test(size_t(f));};
    Travel keys;
    if(down(F::Up)||down(F::Down)||down(F::Left)||down(F::Right)){
        keys.ahead=down(F::Up)-down(F::Down);
        keys.right=down(F::Right)-down(F::Left);
    }else{
        keys.ahead=std::clamp(raw.mRawMove->z,-1.f,1.f);
        keys.right=std::clamp(raw.mRawMove->x,-1.f,1.f);
    }
    keys.rise=(down(F::JumpDown)||down(F::Ascend))-(down(F::SneakDown)||down(F::Descend));
    keys.boost=down(F::SprintDown);
    if(!flight.input(&*c,keys,Clock::now()))return;
    raw.mRawMove.get()=Vec2{};
    raw.mRawInput->mAnalogMoveVector.get()=Vec2{};
    // 26.60 has two non-movement flags. Keep both, including look centering.
    for(size_t i=0;i<size_t(F::Count);++i)
        if(i!=size_t(F::BlockSelectDown) && i!=size_t(F::LookCenter))bits.set(i,false);
}
LL_TYPE_INSTANCE_HOOK(
    SpectatorHand,ll::memory::HookPriority::Normal,ItemInHandRenderer,
    &ItemInHandRenderer::renderFirstPerson,void,BaseActorRenderContext& context,
    Matrix const& projection,ItemContextFlags flags
){
    if(!flight.active(&mClient))origin(context,projection,flags);
}
} // namespace peek::camera
