#pragma once
#include "FlightRig.h"
#include <mc/client/renderer/game/ItemInHandRenderer.h>
#include <mc/client/input/ClientInputHandler.h>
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
// 26.20 exposes the local input handler. Read remapped controls and filter
// the processed movement only. Preserve the device state for held keys.
LL_TYPE_INSTANCE_HOOK(
    FlightInput,ll::memory::HookPriority::Normal,ClientInputHandler,&ClientInputHandler::updatePlayerState,void,
    gsl::not_null<IClientInstance const*> client,MovementAbilitiesComponent const& abilities,
    MobEffectsComponent const& effects,ActorDataFlagComponent const& data,MoveInputComponent& input,
    bool riding,bool water
){
    origin(client,abilities,effects,data,input,riding,water);
    if(!flight.enabled())return;
    auto c=ll::service::getClientInstance();
    if(!c || !flight.active(&*c) || &*c!=client.get() || !c->getLocalPlayer() || c->getLocalPlayer()->getEntityContext().tryGetComponent<MoveInputComponent>()!=&input)return;
    using F=MoveInputState::Flag;
    auto& bits=input.mInputState->mFlagValues.get();
    auto const& raw=input.mRawInputState->mFlagValues.get();
    auto down=[&](F f){return bits.test(size_t(f)) || raw.test(size_t(f));};
    Travel keys;
    if(down(F::Up)||down(F::Down)||down(F::Left)||down(F::Right)){
        keys.ahead=down(F::Up)-down(F::Down);
        keys.right=down(F::Right)-down(F::Left);
    }else{
        keys.ahead=std::clamp(input.mMove->z,-1.f,1.f);
        keys.right=std::clamp(input.mMove->x,-1.f,1.f);
    }
    keys.rise=(down(F::JumpDown)||down(F::Ascend))-(down(F::SneakDown)||down(F::Descend));
    keys.boost=down(F::SprintDown);
    if(!flight.input(&*c,keys,Clock::now()))return;
    input.mMove.get()=Vec2{};
    input.mInputState->mAnalogMoveVector.get()=Vec2{};
    using P=MoveInputComponent::Flag;
    for(auto f:{P::Sneaking,P::Sprinting,P::WantUp,P::WantDown,P::Jumping,P::AutoJumpingInWater})
        input.mFlagValues->set(size_t(f),false);
    // Preserve block selection and look centering.
    for(size_t i=0;i<size_t(F::Count);++i)
        if(i!=size_t(F::BlockSelectDown) && i!=size_t(F::LookCenter))bits.set(i,false);
}
LL_TYPE_INSTANCE_HOOK(
    SpectatorHand,ll::memory::HookPriority::Normal,ItemInHandRenderer,
    &ItemInHandRenderer::renderFirstPerson,void,BaseActorRenderContext& context,
    ItemContextFlags flags
){
    if(!flight.active(&mClient))origin(context,flags);
}
} // namespace peek::camera
