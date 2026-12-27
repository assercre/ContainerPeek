#pragma once
#include <mc/client/input/ClientInputHandler.h>
#include "FlightRig.h"
#include <mc/client/renderer/game/ItemInHandRenderer.h>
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
// Read remapped client controls after the legacy handler updates both views.
LL_TYPE_INSTANCE_HOOK(
    FlightInput,ll::memory::HookPriority::Normal,ClientInputHandler,
    &ClientInputHandler::updatePlayerState,void,
    gsl::not_null<IClientInstance const*> owner,MovementAbilitiesComponent const& abilities,
    MobEffectsComponent const& effects,ActorDataFlagComponent const& flags,MoveInputComponent& input,
    bool riding,bool inWater
){
    origin(owner,abilities,effects,flags,input,riding,inWater);
    if(!flight.enabled() || !flight.active(owner.get()))return;
    using F=MoveInputState::Flag;
    auto const& bits=input.mInputState->mFlagValues.get();
    auto down=[&](F f){return bits.test(size_t(f));};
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
    if(!flight.input(owner.get(),keys,Clock::now()))return;
    input.mMove.get()=Vec2{};
    auto clear=[](MoveInputState& state){
        state.mAnalogMoveVector.get()=Vec2{};
        for(size_t i=0;i<size_t(F::Count);++i)
            if(i!=size_t(F::BlockSelectDown) && i!=size_t(F::LookCenter))state.mFlagValues->set(i,false);
    };
    clear(input.mInputState.get());clear(input.mRawInputState.get());
}
LL_TYPE_INSTANCE_HOOK(
    SpectatorHand,ll::memory::HookPriority::Normal,ItemInHandRenderer,
    &ItemInHandRenderer::renderFirstPerson,void,BaseActorRenderContext& context,
    ItemContextFlags flags
){
    if(!flight.active(&mClient))origin(context,flags);
}
} // namespace peek::camera
